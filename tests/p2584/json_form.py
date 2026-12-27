"""The JSON form of the diagnostics (#2584).

json_form.py NEWLANGC: both forms tell the same refusals and give the same
verdict, and an edit of a fix is right as it stands: with it, the refusal that
it belongs to is gone.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from run import CASES, MANY, PLACE, RIGHT

JSON = "--diagnostic-format=json"
SPELLING = "fn f(a: u8) -> u8 { let mut b = a / a; b }\n"
BYTES = "fn f() -> u8 { \"\t\\\u00e9\" }\n"


def main(compiler):
    wrong = []
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory, "case.nl")

        def run(source, *flags):
            path.write_bytes(source)
            r = subprocess.run([compiler, "--check", *flags, path.name],
                               cwd=directory, capture_output=True, timeout=300)
            return r.returncode, r.stdout, r.stderr.decode()

        def records(source, *flags):
            status, out, text = run(source, JSON, *flags)
            lines = [json.loads(line) for line in text.splitlines()]
            expect("frame", (lines[0]["record"], lines[-1]["record"],
                             lines[-1]["status"], out),
                   ("start", "end", status, b""))
            return status, lines

        def expect(name, got, want):
            if got != want:
                wrong.append(f"{name}: {got!r}, not {want!r}")

        def places(lines):
            return [(r["place"]["start"]["line"], r["code"])
                    for r in lines if r["record"] == "refusal"]

        sources = {name: case[0] for name, case in CASES.items()}
        sources |= {"many": MANY, "right": RIGHT, "spelling": SPELLING,
                    "bytes": BYTES}
        edited = 0
        for name, text in sources.items():
            source = text.encode()
            for flag in "--errors=one", "--errors=some":
                status, _, shown = run(source, flag)
                got, lines = records(source, flag)
                expect(f"{name}, {flag}, verdict", got, status)
                expect(f"{name}, {flag}", places(lines),
                       [(int(l), c) for l, c in PLACE.findall(shown)])
                # The words of every fix are those of the text.
                if flag == "--errors=some":
                    for fix in (f for r in lines if r["record"] == "advice"
                                for f in r["fixes"]):
                        expect(f"{name}, words", fix["text"] in shown, True)
            # Follow the fixes that have an edit, one check after the other.
            for _ in range(20):
                _, lines = records(source)
                if len(lines) < 4:
                    break
                refusal, advice = lines[1:3]
                for r in (refusal["place"], advice["operation"] or
                          refusal["place"]):
                    expect(name + ", place",
                           source[r["start"]["byte"]:r["end"]["byte"]]
                           .decode(), r["text"])
                fixes = [f["edits"] for f in advice["fixes"] if f["edits"]]
                if not fixes:
                    break
                for e in sorted(fixes[-1], reverse=True, key=lambda e:
                                e["replace"]["start"]["byte"]):
                    a, b = (e["replace"][k]["byte"] for k in ("start", "end"))
                    source = source[:a] + e["with"].encode() + source[b:]
                    shift = len(e["with"].encode()) - (b - a)
                    if b <= refusal["place"]["start"]["byte"]:
                        for k in "start", "end":
                            refusal["place"][k]["byte"] += shift
                edited += 1
                after = [r for r in records(source)[1]
                         if r["record"] == "refusal"]
                expect(name + ", fixed",
                       after and (after[0]["code"], after[0]["place"]["start"]
                                  ["byte"]),
                       after and (after[0]["code"], after[0]["place"]["start"]
                                  ["byte"])
                       if not after or (after[0]["code"],
                                        after[0]["place"]["start"]["byte"]) !=
                       (refusal["code"], refusal["place"]["start"]["byte"])
                       else "another place")
        expect("some edits were tried", edited > 20, True)
        status, _, text = run(b"", "--diagnostic-format=json", "--bogus")
        expect("a wrong command", [json.loads(x)["record"] for x in
                                   text.splitlines()],
               ["start", "error", "end"])
    print("\n".join(wrong) or f"{len(sources)} sources, {edited} edits")
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main(str(Path(sys.argv[1]).resolve())))
