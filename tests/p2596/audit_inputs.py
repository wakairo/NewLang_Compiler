"""Each input of the tests, with its summaries next to the check of the bodies (#2596).

usage: audit_inputs.py NEWLANGC PART PARTS CALLS

Where the summaries prove every definition, nothing looks at the body for a call any more, so a wrong summary would
accept a wrong program. Here both look at each call, and a summary may not promise more than the body gives. At least
CALLS calls have to be compared, so that the test cannot become empty. PART of PARTS takes each PARTS-th input.

It also tells of each definition whether the summaries of its calls decide it, or why a body is opened. The attempts to
prove the definitions, which another command writes, have to agree with that."""
import json
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]
part, parts, least = map(int, sys.argv[2:])
TESTS = Path(__file__).resolve().parents[1]
ACCEPTED, REFUSED, NO_C = 0, 3, 4
NOTHING = {"compared": 0, "told_wide": 0, "wrong": {}, "denied": {}}


def reasons(source, lines):
    """What the audit of an accepted source tells of its definitions, but the attempts to prove them do not."""
    ran = subprocess.run([newlangc, "--trace-definition-proofs", source], capture_output=True, text=True, errors="replace")
    tries = {tuple(line.split("\t")[i] for i in (0, 1, 3)) for line in ran.stdout.splitlines()}
    wrong = []
    for made in lines:
        if "definition" not in made:
            continue
        told = (made["definition"], "summaries", "pass") in tries
        # Where the unit needs every body, a definition can have passed by the summaries before that was known.
        right = {"no calls": not told and made["opened"] is None, "summaries": told,
                 "bodies": made["opened"] and (not told or "asked" not in made)}[made["decided"]]
        if not right:
            wrong.append(f"{source}: {made}")
    return "\n".join(wrong)


def audit(source):
    """The numbers of compared calls and of those whose summary comes from the wide search, and what is wrong."""
    ran = subprocess.run([newlangc, "--audit-summaries", source], capture_output=True, text=True, errors="replace")
    lines = [json.loads(line) for line in ran.stdout.splitlines()]
    total = lines[-1] if lines else NOTHING
    right = ran.returncode in (ACCEPTED, REFUSED, NO_C) and not total["wrong"] and not total["denied"]
    wrong = None if right else f"{source}: exit {ran.returncode}\n{ran.stdout}{ran.stderr}"
    if right and ran.returncode == ACCEPTED:
        wrong = reasons(source, lines) or None
    return total["compared"], total["told_wide"], wrong


inputs = sorted(TESTS.rglob("*.nl"))[part::parts]
with ThreadPoolExecutor(2) as workers:
    results = list(workers.map(audit, inputs))
compared = sum(calls for calls, *_ in results)
wide = sum(calls for _, calls, _ in results)
wrong = [told for *_, told in results if told]
print("\n".join(wrong), f"{len(inputs)} inputs, {compared} calls compared, {wide} by a summary of the wide search")
sys.exit(bool(wrong) or compared < least)
