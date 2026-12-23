"""Judge whether main could reuse the result of a pull request's required CI.

Trial for #2449: this only reports. Main still runs every required job.
  inherit.py MAIN_SHA FRONTEND_LOG LLVM_LOG OUTPUT_JSON
The two logs hold this machine's record.py environment, before and after the LLVM setup.
A fact that cannot be read is never treated as equal: it makes the verdict UNKNOWN.
"""

from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import record

ROOT = Path(__file__).resolve().parents[2]
WORKFLOWS = ("compiler-ci.yml", "compiler-frontend-ci.yml")
SHARDS = {"ASan Heavy", "ASan Light A", "ASan Light B"}
YES, NO, UNKNOWN = "継承できる", "できない", "判定不能"

# Everything in the required workflows that depends on the event, the ref, a
# secret or a condition. A line that is not listed here has not been reviewed,
# so the verdict is UNKNOWN until someone decides what it changes on main.
CONDITION = re.compile(r"github\.(event|ref|head_ref|base_ref|actor|triggering_actor)|GITHUB_(EVENT|REF|HEAD|BASE|ACTOR)"
                       r"|secrets\.|vars\.|\bif:")
REVIEWED = {
    # The same for a pull request and for main.
    "if: matrix.name == 'Clang'",
    "if: ${{ always() && matrix.name == 'Clang' }}",
    "if: ${{ always() && matrix.asan_shard }}",
    "if: ${{ always() }}",
    # Only prints the pull request's HEAD.
    'echo "PR head: ${{ github.event.pull_request.head.sha }}"',
    # Main only: saves the verified SDK archive. It has to stay on main.
    "if: github.event_name == 'push' && github.ref == 'refs/heads/main' && steps.sdk-cache.outputs.cache-hit != 'true'",
}
SKIPPED = {
    "Check C formatting and provide exact pinned-formatter correction",
    "Upload formatter suggestions (untrusted; inspect before git apply)",
    "Upload ASan shard inventory and results",
    "Save verified original archive only on trusted successful main push",
}
USES = re.compile(r"\buses:\s*(\S+)")
PINNED = re.compile(r"[\w.-]+/[\w./-]+@[0-9a-f]{40}")
DOWNLOADED = re.compile(r"Download action repository '([^']+)' \(SHA:([0-9a-f]{40})\)")


def marked(log, marker):
    """The last JSON record that a job printed after a marker, or None."""
    found = None
    for line in log.splitlines():
        _, separator, text = line.partition(marker)
        if separator and text.startswith("{"):
            try:
                found = json.loads(text)
            except ValueError:
                return None
    return found


def workflow_facts(texts):
    """Unreviewed conditions and unpinned actions in the required workflows, and the pins."""
    conditions, unpinned, pins = [], [], set()
    for text in texts:
        for line in text.splitlines():
            line = line.strip().removeprefix("- ")
            if line.startswith("#"):
                continue
            if CONDITION.search(line) and line not in REVIEWED:
                conditions.append(line)
            if match := USES.search(line):
                if PINNED.fullmatch(match[1]):  # Logs name the repository without the action's folder.
                    pins.add(re.sub(r"^([^/]+/[^/@]+)[^@]*", r"\1", match[1]))
                else:
                    unpinned.append(match[1])
    return {"unreviewed_conditions": conditions, "unpinned_actions": unpinned, "pins": sorted(pins)}


def decide(main, pull):
    """Return (verdict, differences, missing facts). Pure, so that old runs can be judged by the same rule."""
    differences, missing = [], []

    def equal(what, left, right):
        if left is None or right is None:
            missing.append(f"{what}: {'main' if left is None else 'PR'}側の値が取れない")
        elif left != right:
            differences.append(f"{what}: main={left} PR={right}")

    if main.get("required") is None:
        missing.append("必須の検査の一覧が取れない")
    if main.get("workflows") is None:
        missing.append("workflowの内容が取れない")
    else:
        missing += [f"確認していない実行条件: {line}" for line in main["workflows"]["unreviewed_conditions"]]
        missing += [f"SHAで固定していないAction: {name}" for name in main["workflows"]["unpinned_actions"]]
    if pull is None:
        missing.append("対応するPRを1件に決められない")
        return UNKNOWN, differences, missing

    equal("PRのHEADのtree", main.get("tree"), pull.get("head_tree"))
    registered = {}
    for name in main.get("required") or ():
        job = pull["jobs"].get(name)
        if job is None:
            differences.append(f"{name}: PRのHEADに実行がない")
            continue
        if job["conclusion"] != "success":
            differences.append(f"{name}: 結論が{job['conclusion']}")
            continue
        for step, conclusion in job["steps"]:
            if conclusion != "success" and not (conclusion == "skipped" and step in SKIPPED):
                differences.append(f"{name}: 手順「{step}」が{conclusion}")
        environment = job.get("environment") or {}
        equal(f"{name}: 検査したtree", main.get("tree"), environment.get("tree"))
        ours, theirs = (main.get("environments") or {}).get(name) or {}, environment.get("same") or {}
        if not ours or not theirs:
            missing.append(f"{name}: {'main' if not ours else 'PR'}側の環境の記録がない")
        for key in sorted(ours.keys() | theirs.keys()) if ours and theirs else ():
            equal(f"{name}: {key}", ours.get(key), theirs.get(key))
        if not job.get("actions"):
            missing.append(f"{name}: 使ったActionsの版が取れない")
        elif main.get("workflows"):
            for action, sha in job["actions"]:
                if action not in main["workflows"]["pins"] or not action.endswith("@" + sha):
                    differences.append(f"{name}: Action {action} が {sha} に解決された")
        results = job.get("results")
        if not results:
            missing.append(f"{name}: 試験の実行件数の記録がない")
            continue
        if not results["executed"] or results["passed"] != results["executed"]:
            differences.append(f"{name}: 実行{results['executed']}件のうち合格{results['passed']}件")
        registered[name] = results
        if name not in SHARDS and results["executed_sha256"] != results["registered_sha256"]:
            differences.append(f"{name}: 登録{results['registered']}件と、実行した試験が一致しない")
    if SHARDS <= registered.keys():
        ran = sum(registered[name]["executed"] for name in SHARDS)
        if {ran} != {registered[name]["registered"] for name in SHARDS}:
            differences.append(f"ASan: 3つのjobの実行が合計{ran}件で、登録と一致しない")
    return (NO if differences else UNKNOWN if missing else YES), differences, missing


class Github:
    def __init__(self, repository):
        self.base = f"repos/{repository}/"

    def raw(self, path):
        done = subprocess.run(["gh", "api", self.base + path], capture_output=True, check=False)
        if done.returncode != 0:
            print(f"cannot read {path}: {done.stderr.decode(errors='replace').strip()}", file=sys.stderr)
            return None
        return done.stdout

    def json(self, path):
        raw = self.raw(path)
        return None if raw is None else json.loads(raw)

    def items(self, path, key=None):
        """All pages, or None: a partial list must not look complete."""
        found, page = [], 1
        while True:
            data = self.json(f"{path}{'&' if '?' in path else '?'}per_page=100&page={page}")
            if data is None:
                return None
            batch = data[key] if key else data
            found += batch
            if len(batch) < 100:
                return found
            page += 1


def required_checks(github):
    rules = github.items("rules/branches/main")
    names = {check["context"] for rule in rules or () if rule["type"] == "required_status_checks"
             for check in rule["parameters"]["required_status_checks"]}
    return sorted(names) or None


def merged_pull(github, sha, parents):
    pulls = [pull for pull in github.items(f"commits/{sha}/pulls") or ()
             if pull["merged_at"] and pull["merge_commit_sha"] == sha and pull["base"]["ref"] == "main"]
    if len(pulls) > 1:  # A combined pull request also closes the ones it contains.
        pulls = [pull for pull in pulls if pull["head"]["sha"] == parents[-1]]
    return pulls[0] if len(pulls) == 1 else None


def latest_jobs(github, head, event):
    """Name -> newest job of each required workflow. A rerun lists untouched jobs again; use their real run."""
    found, runs = {}, []
    for workflow in WORKFLOWS:
        listed = github.items(f"actions/workflows/{workflow}/runs?head_sha={head}&event={event}", "workflow_runs")
        if not listed:
            continue
        run = max(listed, key=lambda item: item["id"])
        runs.append(run)
        jobs = github.items(f"actions/runs/{run['id']}/jobs?filter=all", "jobs") or []
        for job in sorted(jobs, key=lambda item: item["run_attempt"]):
            earlier = found.get(job["name"])
            copied = earlier and job["started_at"] == earlier["started_at"] and job["conclusion"] == earlier["conclusion"]
            if not copied:
                found[job["name"]] = job
    return found, runs


def job_facts(github, job):
    raw = github.raw(f"actions/jobs/{job['id']}/logs") if job["conclusion"] == "success" else None
    log = (raw or b"").decode("utf-8", errors="replace")
    return {
        "conclusion": job["conclusion"] or job["status"],
        "run": job["run_id"], "attempt": job["run_attempt"], "job": job["id"], "url": job["html_url"],
        "log_sha256": sha256(raw).hexdigest() if raw else None,
        "steps": [[step["name"], step["conclusion"]] for step in job["steps"]],
        "actions": sorted(set(DOWNLOADED.findall(log))),
        "environment": marked(log, record.ENVIRONMENT),
        "results": marked(log, record.RESULTS),
    }


def pull_facts(github, sha, parents, required):
    pull = merged_pull(github, sha, parents)
    if pull is None:
        return None
    head = pull["head"]["sha"]
    commit = github.json(f"git/commits/{head}")
    jobs, _ = latest_jobs(github, head, "pull_request")
    return {"number": pull["number"], "head": head, "head_tree": commit and commit["tree"]["sha"],
            "jobs": {name: job_facts(github, jobs[name]) for name in required or () if name in jobs}}


def describe(evidence):
    main, pull = evidence["main"], evidence["pull"]
    lines = [f"### PRの必須CIの継承判定: {evidence['verdict']}", "",
             "試行中です。判定にかかわらず、mainの必須CIは全件実行します。", "",
             f"- main `{main['sha']}` / tree `{main['tree']}`"]
    if pull:
        lines += [f"- PR #{pull['number']} / HEAD `{pull['head']}` / tree `{pull['head_tree']}`", "",
                  "| 必須の検査 | 結論 | 試行 | 検査したcommit | 合格 / 実行 |", "|---|---|---:|---|---:|"]
        for name, job in pull["jobs"].items():
            commit = (job["environment"] or {}).get("commit") or "不明"
            results = job["results"]
            count = f"{results['passed']} / {results['executed']}" if results else "不明"
            lines.append(f"| [{name}]({job['url']}) | {job['conclusion']} | {job['attempt']} | `{commit[:12]}` | {count} |")
    for title, reasons in (("一致しない項目", evidence["differences"]), ("取れない項目", evidence["missing"])):
        if reasons:
            lines += ["", f"**{title}**", ""] + [f"- {reason}" for reason in reasons]
    return "\n".join(lines) + "\n"


def main(sha, frontend_log, llvm_log, output):
    github = Github(os.environ["GITHUB_REPOSITORY"])
    frontend, llvm = ((marked(Path(log).read_text(encoding="utf-8"), record.ENVIRONMENT) or {}).get("same")
                      for log in (frontend_log, llvm_log))
    tree = record.output("git", "-C", str(ROOT), "rev-parse", f"{sha}^{{tree}}")
    parents = (record.output("git", "-C", str(ROOT), "log", "-1", "--format=%P", sha) or sha).split()
    required = required_checks(github)
    ours = {name: frontend if name.startswith("Production CHECK") else llvm for name in required or ()}
    facts = {"sha": sha, "tree": tree, "required": required, "environments": ours,
             "workflows": workflow_facts((ROOT / ".github/workflows" / name).read_text(encoding="utf-8")
                                         for name in WORKFLOWS)}
    pull = pull_facts(github, sha, parents, required)
    verdict, differences, missing = decide(facts, pull)
    evidence = {"verdict": verdict, "differences": differences, "missing": missing, "main": facts, "pull": pull}
    Path(output).write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    text = describe(evidence)
    print(text)
    record.append_summary(text)


if __name__ == "__main__":
    main(*sys.argv[1:])
