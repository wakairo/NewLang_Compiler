"""Select only on known PR changes against the checked-out merge's first parent."""
import json
import os
from pathlib import Path
import subprocess

CORPUS = "ci/minimum/corpus.tsv"


def classify(paths):
    if not paths or any(not path or path.startswith(".github/") for path in paths):
        return "Full"
    return "PR"


def prefixes(paths):
    return sorted({parts[1] for path in paths if path.startswith("tests/")
                   and len(parts := path.split("/", 2)) == 3 and parts[1]})


def changed_rows(diff):
    """The test directories of the corpus rows a PR adds, removes or changes."""
    rows = [line[1:].split("\t") for line in diff.splitlines()
            if line[:1] in ("+", "-") and line.count("\t") == 2]
    # tests/generated/p1234/x.nl stands for an input that p1234 writes itself.
    return prefixes([name.replace("tests/generated/", "tests/", 1) for name, _, _ in rows])


def choose():
    if os.getenv("GITHUB_EVENT_NAME") != "pull_request":
        return "Full", []
    try:
        pr = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_bytes())["pull_request"]
        if any(label["name"] == "ci-full" for label in pr["labels"]):
            return "Full", []
        parents = subprocess.check_output(["git", "show", "-s", "--format=%P", "HEAD"]).decode().split()
        if parents != [pr["base"]["sha"], pr["head"]["sha"]]:
            return "Full", []
        diff = subprocess.check_output(["git", "diff", "--no-renames", "--name-only", "-z", "HEAD^1", "HEAD"])
        if not diff.endswith(b"\0"):
            return "Full", []
        paths = diff[:-1].decode().split("\0")
        changed = prefixes(paths)
        if CORPUS in paths:
            diff = subprocess.check_output(["git", "diff", "--no-renames", "-U0", "HEAD^1", "HEAD", "--", CORPUS])
            changed = sorted({*changed, *changed_rows(diff.decode())})
        return classify(paths), changed
    except (OSError, ValueError, KeyError, TypeError, subprocess.CalledProcessError) as error:
        print(f"Cannot determine changes ({error}), running Full")
        return "Full", []


if __name__ == "__main__":
    scope, changed = choose()
    print(f"Required CTest scope = {scope}")
    with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as stream:
        print("NEWLANG_TEST_SCOPE=" + scope, file=stream)
        print("NEWLANG_TEST_PREFIXES=" + json.dumps(changed), file=stream)
