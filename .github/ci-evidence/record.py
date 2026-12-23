"""Print what a CI job ran on, and how long it took against its limits.

Diagnostics only: nothing here decides whether a job passes.
  record.py environment JOB
  record.py durations JOB BUILD_DIR LIMIT_MINUTES STARTED_EPOCH
Each command prints one line that inherit.py reads back from the job log.
"""

from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import time

ENVIRONMENT = "CI-EVIDENCE-ENVIRONMENT "
RESULTS = "CI-EVIDENCE-RESULTS "
TOOLS = ("gcc", "gcc-14", "g++-14", "clang-23", "cmake", "make", "ld", "python3", "zstd")
WARN = 0.6
SHOWN = 10


def output(*command):
    try:
        done = subprocess.run(command, capture_output=True, text=True, check=False)
    except OSError:
        return None
    return done.stdout.strip() if done.returncode == 0 and done.stdout.strip() else None


def digest(text):
    return sha256(text.encode("utf-8")).hexdigest() if text else None


def cpu_model():
    try:
        match = re.search(r"^model name\s*:\s*(.+)$", Path("/proc/cpuinfo").read_text(encoding="utf-8"), re.MULTILINE)
    except OSError:
        return None
    return match[1] if match else None


def environment(job):
    versions = {tool: (output(tool, "--version") or "").split("\n")[0] or None if shutil.which(tool) else "absent"
                for tool in TOOLS}
    return {
        "job": job,
        "commit": output("git", "rev-parse", "HEAD"),
        "tree": output("git", "rev-parse", "HEAD^{tree}"),
        # Compared between the pull request and main.
        "same": {
            "image": os.environ.get("ImageOS"),
            "image_version": os.environ.get("ImageVersion"),
            "machine": platform.machine(),
            "cpus": os.cpu_count(),
            "packages_sha256": digest(output("dpkg-query", "-W", "-f=${binary:Package}=${Version}\n")),
            **{f"version:{tool}": version for tool, version in versions.items()},
        },
        # Explains speed. Hosted runners differ here from job to job.
        "host": {"cpu": cpu_model(), "kernel": platform.release()},
    }


def executed(log):
    """Test name -> (seconds, passed), from CTest's own log."""
    tests = {}
    name = None
    for line in log.splitlines():
        if match := re.fullmatch(r"\d+/\d+ Test: (.+)", line):
            name = match[1]
        elif name and (match := re.fullmatch(r"Test time =\s*([\d.]+) sec", line)):
            tests[name] = [float(match[1]), False]
        elif name in tests and line in ("Test Passed.", "Test Pass Reason:"):
            tests[name][1] = True
    return tests


def durations(job, build, limit_minutes, started, now):
    log = build / "Testing/Temporary/LastTest.log"
    if not log.is_file():  # CTest was stopped before it could rename its log.
        log = log.with_name("LastTest.log.tmp")
    raw = log.read_text(encoding="utf-8", errors="replace")
    tests = executed(raw)
    # Only now: listing the tests overwrites that log.
    inventory = json.loads(output("ctest", "--test-dir", str(build), "--show-only=json-v1"))
    limits = {test["name"]: next((item["value"] for item in test["properties"] if item["name"] == "TIMEOUT"), 1500.0)
              for test in inventory["tests"]}
    minutes = (now - started) / 60
    rows = sorted(((seconds / limits[name], seconds, limits[name], name)
                   for name, (seconds, _) in tests.items() if name in limits), reverse=True)
    result = {
        "job": job,
        "deferred_cases": re.findall(r"^DEFERRED (.+)$", raw, re.M),
        "unreached_cases": re.findall(r"^UNREACHED (.+)$", raw, re.M),
        "pending_cases": re.findall(r"^PENDING (.+)$", raw, re.M),
        "scope": os.environ.get("NEWLANG_TEST_SCOPE"),
        "test_seconds": round(sum(seconds for seconds, _ in tests.values()), 2),
        "coverage": "".join("1" if name in tests else "0" for name in sorted(limits)),
        "registered": len(limits),
        "registered_sha256": digest("\n".join(sorted(limits))),
        "executed": len(tests),
        "executed_sha256": digest("\n".join(sorted(tests))),
        "passed": sum(passed for _, passed in tests.values()),
        "minutes": round(minutes, 1),
        "limit_minutes": limit_minutes,
    }
    return result, rows


def table(rows):
    lines = ["| Test | Seconds | Limit | Used |", "|---|---:|---:|---:|"]
    lines += [f"| `{name}` | {seconds:.0f} | {limit:.0f} | {used:.0%} |" for used, seconds, limit, name in rows]
    return "\n".join(lines)


def report(result, rows):
    used = result["minutes"] / result["limit_minutes"]
    near = [row for row in rows if row[0] > WARN]
    text = (f"{result['minutes']:.0f} of {result['limit_minutes']:.0f} minutes ({used:.0%}); "
            f"{len(near)} of {result['executed']} tests above {WARN:.0%} of their limit")
    if near:
        text += f"; closest {near[0][3]} at {near[0][0]:.0%}"
    summary = (f"### {result['job']}: time against limits\n\n{text}\n\n"
               f"Closest to their limit\n\n{table(rows[:SHOWN])}\n\n"
               f"Longest\n\n{table(sorted(rows, key=lambda row: -row[1])[:SHOWN])}\n")
    summary += f"\n{result.get('scope')} · cumulative CTest seconds {result.get('test_seconds')}\n"
    summary += "\n仕様上の合格に含めない観測\n"
    for key, label in (("pending_cases", "保留"), ("deferred_cases", "Deferred（公開範囲外）"),
                       ("unreached_cases", "拒否理由の検査に未到達")):
        cases = result.get(key, [])
        summary += f"\n{label} {len(cases)} 件\n"
        summary += "".join(f"- {case}\n" for case in cases)
    level = "warning" if near or used > WARN else "notice"
    return summary, f"::{level} title=Time against limits::{text}"


def append_summary(text):
    if path := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(path, "a", encoding="utf-8") as summary:
            summary.write(text + "\n")


def main(arguments):
    if arguments[0] == "environment":
        print(ENVIRONMENT + json.dumps(environment(arguments[1]), sort_keys=True))
        return
    _, job, build, limit_minutes, started = arguments
    result, rows = durations(job, Path(build), float(limit_minutes), float(started), time.time())
    print(RESULTS + json.dumps(result, sort_keys=True))
    summary, annotation = report(result, rows)
    append_summary(summary)
    print(annotation)


if __name__ == "__main__":
    main(sys.argv[1:])
