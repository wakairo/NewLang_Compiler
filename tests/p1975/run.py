"""Exercise the selected named helper with default and named C17 output."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import accepted, variants


tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1957/run.py"))
native, run, state = (support[k] for k in ("native", "run", "state"))
observe = runpy.run_path(str(tests / "p1738/run.py"))["observe"]


def emit(work, compiler, text, diagnostic):
    source = work / "input.nl"
    source.write_text(text)
    named = work / "named"
    named.mkdir()
    existing, absent = named / "existing.c", named / "absent.c"
    existing.write_bytes(b"/* prior complete C17 output */\n")
    before = state(existing)
    commands = {
        "check": [compiler, "--check", source],
        "emit": [compiler, source],
        "old": [compiler, "--emit-c17-to", existing, source],
        "absent": [compiler, "--emit-c17-to", absent, source],
    }
    stderr = None
    code = b""
    for label, args in commands.items():
        result = run(work, label, args, 3 if diagnostic else 0)
        if diagnostic:
            tag = f"[{diagnostic}]".encode()
            assert not result.stdout and tag in result.stderr
            assert stderr is None or stderr == result.stderr
            stderr = result.stderr
            assert state(existing) == before and set(named.iterdir()) == {existing}
        elif label == "emit":
            assert not result.stderr and result.stdout
            code = result.stdout
        else:
            assert not result.stdout and not result.stderr
    if diagnostic == "NUMERIC-CONVERSION-PRECISION":
        span = re.search(rb":(\d+):(\d+)-(\d+):(\d+): error", stderr)
        offset = text.index("u8(bytes)")
        prefix = text[:offset]
        line = prefix.count("\n") + 1
        column = offset - prefix.rfind("\n")
        assert span and tuple(map(int, span.groups())) == (line, column, line, column + len("u8(bytes)"))
    if diagnostic is None:
        assert set(named.iterdir()) == {existing, absent}
        assert code == existing.read_bytes() == absent.read_bytes()
    return code, existing


def main(compiler, cc, sanitizer):
    for name, text, field, prediction in accepted():
        with TemporaryDirectory(prefix="p1975-") as folder:
            work = Path(folder)
            code, raw = emit(work, compiler, text, None)
            watched = work / "observed.c"
            watched.write_bytes(observe(code, str(field).encode(), late_descriptor=True))
            native(work, cc, sanitizer, raw, b"")
            native(work, cc, sanitizer, watched, prediction)
            print(name, prediction.decode().strip(), flush=True)
    for name, text, diagnostic in variants():
        with TemporaryDirectory(prefix="p1975-") as folder:
            work = Path(folder)
            _, raw = emit(work, compiler, text, diagnostic)
            if diagnostic is None:
                native(work, cc, sanitizer, raw, b"")
            print(name, diagnostic, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
