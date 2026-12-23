"""Select only on known PR changes against the checked-out merge's first parent."""
import json
import os
from pathlib import Path
import subprocess

from run import rollback_map


def classify(paths):
    if not paths:
        return "Full"
    inputs = {"tests/p1738/source/" + row["source"] for row in rollback_map().values()}
    for path in paths:
        if (not path or path in inputs or path.startswith((".github/", "cmake/"))
                or Path(path).name == "CMakeLists.txt" or path.endswith(".cmake")
                or (path.startswith("tests/p1673/") and path.endswith((".c", ".h")))):
            return "Full"
    return "PR"


def choose():
    if os.getenv("GITHUB_EVENT_NAME") != "pull_request":
        return "Full"
    try:
        pr = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_bytes())["pull_request"]
        if any(label["name"] == "ci-full" for label in pr["labels"]):
            return "Full"
        parents = subprocess.check_output(["git", "show", "-s", "--format=%P", "HEAD"]).decode().split()
        if parents != [pr["base"]["sha"], pr["head"]["sha"]]:
            return "Full"
        diff = subprocess.check_output(["git", "diff", "--no-renames", "--name-only", "-z", "HEAD^1", "HEAD"])
        if not diff.endswith(b"\0"):
            return "Full"
        return classify(diff[:-1].decode().split("\0"))
    except (OSError, ValueError, KeyError, TypeError, subprocess.CalledProcessError) as error:
        print(f"Cannot determine changes ({error}), running Full")
        return "Full"


if __name__ == "__main__":
    scope = choose()
    print(f"Required CTest scope = {scope}")
    with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as stream:
        print("NEWLANG_TEST_SCOPE=" + scope, file=stream)
