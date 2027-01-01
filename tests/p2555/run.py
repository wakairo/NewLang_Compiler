"""Check functions that write and then return: the result and the state join.

`forms N` compiles a third of the forms that used to split, and runs some.
`believed` lets a caller use what was written as an index: only a value that
every way out leaves small may pass.  `owners` damages each duty of an owner.
"""

import itertools
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402


HERE = Path(__file__).resolve().parent
FORMS = runpy.run_path(str(HERE / "forms.py"))
HEAPS = runpy.run_path(str(HERE.parent / "p2507" / "run.py"))
SUPPORT, observed = HEAPS["SUPPORT"], HEAPS["observed"]
CELLS, EMPTY = list(FORMS["cells"]()), FORMS["EMPTY"]
SUMS, PLACES = ("flag", "num", "option"), ("scalar", "field", "ring", "sum", "payload")
DUTIES = ("P3-USE-AFTER-CONSUME", "P5-SCOPE-OBLIGATION", "P6-AVAILABILITY-JOIN",
          "P14-CONTINUE-AVAILABILITY", "P14-BREAK-AVAILABILITY")


def split(cell):
    result, target, shape, _ = cell
    if target == "own":
        return shape in ("all-return", "extracted")
    if target in ("sum", "payload") and shape == "if-return" and result in ("unit", "int"):
        return True
    return result in SUMS and target != "scalar" and shape in ("if", "if-return", "flag")


def main(compiler, host, sanitizer, part):
    mine = turns()
    with TemporaryDirectory(prefix="p2555-") as temporary:
        work = Path(temporary)
        path = work / "form.nl"

        def accepted(text, name):
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode == 0, (name, result.stderr)

        def refused(text, name, codes):
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode, (name, "accepted")
            assert any(f"[{code}]".encode() in result.stderr for code in codes), (
                name, result.stderr)

        if part == "believed":
            for cell in CELLS:
                result, target, shape, writes = cell
                if result not in ("option", "ans") or target not in PLACES or (
                        shape in ("match", "match-return", "end-break")):
                    continue
                for values in itertools.product(*((3, 9) if used else (0,) for used in writes)):
                    if not mine():
                        continue
                    text = FORMS["believed"](cell, values)
                    if max(FORMS["left"](cell, values)) > 4:
                        refused(text, (cell, values), ("SPAN-ELEMENT-BOUNDS",))
                    elif not writes[2]:  # a loop keeps no range of what an iteration writes
                        accepted(text, (cell, values))
        elif part == "owners":
            for cell in CELLS:
                result, target, shape, writes = cell
                if target != "own" or result not in ("unit", "option", "heap", "ans") or (
                        sum(writes) == 2):
                    continue
                for name, text in FORMS["damaged"](cell):
                    if not mine():
                        continue
                    refused(FORMS["DECLARATIONS"] + text + EMPTY, (cell, name), DUTIES)
        else:
            for cell in itertools.product(FORMS["TARGETS"], (False, True), (False, True)):
                if cell[0] != "own" and mine():
                    accepted(FORMS["DECLARATIONS"] + FORMS["nested"](*cell) + EMPTY, cell)
            chosen = [cell for cell in CELLS if split(cell)]
            others = [cell for cell in CELLS if not split(cell)][::11]
            for number, cell in enumerate((chosen + others)[int(part)::3]):
                if not mine():
                    continue
                text, calls = FORMS["program"](cell)
                name = "-".join(cell[:3]) + "".join(map(str, cell[3]))
                accepted(text + EMPTY, name)
                if number % 5:
                    path.write_text(text + calls)
                    SUPPORT["success"](compiler, path)
                else:
                    run = work / f"{name}.nl"
                    run.write_text(text + calls)
                    observed(work, compiler, host, sanitizer, run, {0: None, 1: None})


if __name__ == "__main__":
    main(*sys.argv[1:])
