"""Check refs to one element, and to one of its fields.

The numbered parts run the programs of forms.py and pairs.py and compare every
value they leave, and `nested` those of nested.py and pointers.py.  `errors`
refuses each wrong program of errors.py, accepts the right one beside it, and
runs elements that C passes.
"""

from pathlib import Path
import re
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part as mine  # noqa: E402


HERE = Path(__file__).resolve().parent
FORMS = runpy.run_path(str(HERE / "forms.py"))
PAIRS = runpy.run_path(str(HERE / "pairs.py"))
NESTED = runpy.run_path(str(HERE / "nested.py"))
POINTERS = runpy.run_path(str(HERE / "pointers.py"))
ERRORS = runpy.run_path(str(HERE / "errors.py"))
HEAPS = runpy.run_path(str(HERE.parent / "p2507" / "run.py"))
SUPPORT, observed = HEAPS["SUPPORT"], HEAPS["observed"]
PARTS = 4


def programs():
    for cell in FORMS["CELLS"]:
        yield "-".join(cell), FORMS["program"](*cell)
    for place in PAIRS["PLACES"]:
        for name in PAIRS["PAIRS"]:
            yield f"pair-{name}-{place}", PAIRS["pair"](name, place)
        for name in PAIRS["ROWS"]:
            for index in FORMS["INDICES"]:
                yield f"row-{name}-{place}-{index}", PAIRS["row"](name, place, index)


def nested():
    for cell in NESTED["CELLS"]:
        yield "-".join(cell), NESTED["program"](*cell)
    yield from POINTERS["right"]()


def writes_one_field(compiler, work):
    """The function that stores two fields never writes the whole element."""
    path = work / "one.nl"
    path.write_text(FORMS["program"]("two", "span", "variable"))
    text = SUPPORT["success"](compiler, path).decode()
    act = next(body for body in re.split(r"\n(?=static )", text) if body.count("nl_incoming") == 4)
    assert len(re.findall(r"= &\(\w+->f[01]\);", act)) == 2, act
    assert len(re.findall(r"^ +\*nl_field_ref_\d+ = ", act, re.M)) == len(re.findall(r"^ +\*", act, re.M)) == 2, act


def entry(compiler, host, sanitizer, work):
    path = work / "entry.nl"
    path.write_text(PAIRS["ENTRY"])
    SUPPORT["success"](compiler, "--emit-c-library", work / "entry", path)
    (work / "host.c").write_text(PAIRS["HOST"])
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    for opt in ("-O0", "-O3"):
        SUPPORT["success"](host, *SUPPORT["STRICT"], *flags, opt, work / "host.c", work / "entry.c",
                           "-o", work / "host")
        result = subprocess.run([work / "host"], capture_output=True, text=True, timeout=30)
        assert result.returncode == 0 and not result.stderr, (opt, result)


def main(compiler, host, sanitizer, part):
    with TemporaryDirectory(prefix="p2556-") as temporary:
        work = Path(temporary)
        if part != "errors":
            some = nested() if part == "nested" else list(programs())[int(part)::PARTS]
            for name, text in mine(some):
                path = work / f"{name}.nl"
                path.write_text(text)
                observed(work, compiler, host, sanitizer, path, {0: None})
            return
        path = work / "case.nl"
        for name, wrong, right, code in [*map(ERRORS["programs"], ERRORS["CASES"]), *NESTED["stale"]()]:
            path.write_text(right)
            SUPPORT["success"](compiler, "--check", path)
            path.write_text(wrong)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode, (name, "accepted")
            assert f"[{code}]".encode() in result.stderr, (name, code, result.stderr)
        for name, (text, code) in POINTERS["REFUSED"].items():
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode and f"[{code}]".encode() in result.stderr, (name, code, result.stderr)
        writes_one_field(compiler, work)
        entry(compiler, host, sanitizer, work)


if __name__ == "__main__":
    main(*sys.argv[1:])
