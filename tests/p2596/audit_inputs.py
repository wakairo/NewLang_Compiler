"""Each input of the tests, with its summaries next to the check of the bodies (#2596).

usage: audit_inputs.py NEWLANGC PART PARTS CALLS

Where the summaries prove every definition, nothing looks at the body for a call any more, so a wrong summary would
accept a wrong program. Here both look at each call, and a summary may not promise more than the body gives. At least
CALLS calls have to be compared, so that the test cannot become empty. PART of PARTS takes each PARTS-th input."""
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]
part, parts, least = map(int, sys.argv[2:])
TESTS = Path(__file__).resolve().parents[1]
ACCEPTED, REFUSED, NO_C = 0, 3, 4


def audit(source):
    """The number of compared calls, and what is wrong."""
    ran = subprocess.run([newlangc, "--audit-summaries", source], capture_output=True, text=True, errors="replace")
    total = json.loads(ran.stdout.splitlines()[-1]) if ran.stdout else {"compared": 0, "wrong": {}, "denied": {}}
    right = ran.returncode in (ACCEPTED, REFUSED, NO_C) and not total["wrong"] and not total["denied"]
    return total["compared"], None if right else f"{source}: exit {ran.returncode}\n{ran.stdout}{ran.stderr}"


inputs = sorted(TESTS.rglob("*.nl"))[part::parts]
with ThreadPoolExecutor(2) as workers:
    results = list(workers.map(audit, inputs))
compared = sum(calls for calls, _ in results)
wrong = [told for _, told in results if told]
print("\n".join(wrong), f"{len(inputs)} inputs, {compared} calls compared")
sys.exit(bool(wrong) or compared < least)
