"""Check Return in a loop: sums, Options and owners.

The numbered parts run every form of forms.py and compare its values and the
order of its allocations and releases.  `errors` runs each right program of
errors.py and refuses the wrong one beside it, with and without its calls.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
FORMS = runpy.run_path(str(HERE / "forms.py"))
ERRORS = runpy.run_path(str(HERE / "errors.py"))
HEAPS = runpy.run_path(str(HERE.parent / "p2507" / "run.py"))
SUPPORT, observed = HEAPS["SUPPORT"], HEAPS["observed"]
PARTS = 3


def main(compiler, host, sanitizer, part):
    with TemporaryDirectory(prefix="p2544-") as temporary:
        work = Path(temporary)

        def runs(name, text, traces):
            path = work / f"{name}.nl"
            path.write_text(text)
            observed(work, compiler, host, sanitizer, path, traces)

        if part == "errors":
            path = work / "form.nl"
            for name, (right, wrong, code) in ERRORS["ERRORS"].items():
                runs(name, "".join(right), {refused: None for refused in range(4)})
                path.write_text(right[0] + ERRORS["EMPTY"])
                SUPPORT["success"](compiler, "--check", path)
                for calls in (wrong[1], ERRORS["EMPTY"]):
                    path.write_text(wrong[0] + calls)
                    result = SUPPORT["run"](compiler, "--check", path)
                    assert result.returncode, (name, "accepted")
                    assert f"[{code}]".encode() in result.stderr, (name, code, result.stderr)
            return
        for cell in FORMS["CELLS"][int(part)::PARTS]:
            kind, place, way = cell
            name, text = "-".join(cell), FORMS["program"](*cell)
            runs(name, text, {0: FORMS["trace"](kind, place)})
            if place == "inner":
                # After a refused allocation the end is reached early.
                early = text.replace("assert(got == want)", "unit")
                runs(f"{name}-refused", early, {refused: None for refused in range(1, 8)})


if __name__ == "__main__":
    main(*sys.argv[1:])
