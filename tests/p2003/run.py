"""Read the actual scalar after one named or inline scoped exchange."""

from contextlib import nullcontext
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import positive, variants


tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1957" / "run.py"))
native, run, state = (support[name] for name in ("native", "run", "state"))
descriptor = runpy.run_path(str(tests / "p1718" / "run.py"))
observe_inline, one = (descriptor[name] for name in ("observe", "one"))
observe_named = runpy.run_path(str(tests / "p1738" / "run.py"))["observe"]
LOCAL = rb"(nl_local_\d+)"


def observe(raw, oracle):
    field = str(oracle["index"]).encode()
    other = b"1" if field == b"0" else b"0"
    named = oracle["profile"] == "named-late"
    code = (observe_named(raw, field, late_descriptor=True) if named
            else observe_inline(raw, field, early=oracle["profile"] == "direct-early"))
    ctor = one(rb"^    struct \{ uint8_t f0; uint8_t f1; \} " + LOCAL + rb" = [^\n]+;\n", code)
    target = ctor[1] + rb"\.f" + field
    writer = one(rb"^        uint8_t \*const " + LOCAL + rb" = &" + target + rb";\n", code)
    exchange = (rb"(nl_qty_fn_\d+)\(" + writer[1] + rb", nl_local_\d+\);\n" if named
                else rb"\*" + writer[1] + rb";\n        \*" + writer[1] + rb" = nl_local_\d+;\n")
    update = one(rb"^        " + LOCAL + rb" = " + exchange + rb"    \}\n", code)
    origins = {
        "current": one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", code),
        "sibling": one(rb"^    const uint8_t " + LOCAL + rb" = " + ctor[1] + rb"\.f" + other + rb";\n", code),
        "displaced": one(rb"^    const uint8_t " + LOCAL + rb" = " + update[1] + rb";\n", code),
    }
    actual = origins[oracle["origin"]][1]
    last = origins["displaced"].end()
    assert update.end() <= origins["current"].start() < origins["sibling"].start() < last
    if oracle["alias"]:
        alias = one(rb"^    uint8_t " + LOCAL + rb" = " + actual + rb";\n", code)
        assert last <= alias.start()
        actual, last = alias[1], alias.end()
    call = one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + actual + rb"\);\n", code)
    copy = one(rb"^    uint8_t " + LOCAL + rb" = " + call[1] + rb";\n", code)
    assert last <= call.start() < copy.start() and code.count(call[2] + b"(") == 2
    helper = one(rb"^static uint8_t " + call[2] + rb"\(uint8_t " + LOCAL + rb"\)\n\{\n"
                 rb"    uint8_t " + LOCAL + rb" = \1;\n    \(void\)\2;\n", code)
    assert code[helper.end():].startswith(b"    return " + helper[2] + b";\n}\n")

    def trace(label, values):
        pattern = b",".join(b"%u" for _ in values)
        args = b", ".join(b"(unsigned)" + value for value in values)
        return b'    printf("' + label + b',' + pattern + b'\\n", ' + args + b');\n'

    for offset, line in sorted(((helper.end(), trace(b"reader", helper.groups())),
                                (copy.end(), trace(b"caller", (actual, call[1], copy[1])))),
                               reverse=True):
        code = code[:offset] + line + code[offset:]
    keys = ("bytes", "input", "displaced", "current", "sibling")
    if not named:
        keys = ("count", *keys)
    before = ",".join(str(oracle[key]) for key in keys)
    formal, result, copied = (oracle[key] for key in ("formal", "result", "caller_copy"))
    return code, f"{before}\nreader,{formal},{result}\ncaller,{formal},{result},{copied}\n".encode()


def verify(work, text, compiler, verdict):
    source = work / "input.nl"
    source.write_text(text)
    check_status, emit_status, diagnostic = verdict or (0, 0, "")
    tag = f"[{diagnostic}]".encode()
    destination = work / "output"
    destination.mkdir()
    old, absent = destination / "prior.c", destination / "absent.c"
    old.write_bytes(b"/* prior complete C17 output */\n")
    before = state(old)
    check = run(work, "check", [compiler, "--check", source], check_status)
    assert not check.stdout and (tag in check.stderr if check_status else not check.stderr)
    emitted = run(work, "emit", [compiler, source], emit_status)
    for path in (old, absent):
        named = run(work, path.stem, [compiler, "--emit-c17-to", path, source], emit_status)
        assert not named.stdout and named.stderr == emitted.stderr
    if emit_status:
        assert not emitted.stdout and tag in emitted.stderr
        assert list(destination.iterdir()) == [old] and state(old) == before
        if diagnostic == "NUMERIC-CONVERSION-PRECISION":
            cast = "u8(bytes)"
            start = text.index(cast)
            line = text.count("\n", 0, start) + 1
            column = start - text.rfind("\n", 0, start)
            span = f":{line}:{column}-{line}:{column + len(cast)}:".encode()
            assert span in check.stderr
        return None
    assert not emitted.stderr and emitted.stdout == old.read_bytes() == absent.read_bytes()
    assert set(destination.iterdir()) == {old, absent}
    return old


def main(compiler, cc, sanitizer, record=None):
    directory = TemporaryDirectory(prefix="p2003-") if record is None else nullcontext(record)
    with directory as path:
        root = Path(path)
        for name, text, oracle in positive():
            work = root / name
            work.mkdir(parents=True)
            raw = verify(work, text, compiler, None)
            instrumented, expected = observe(raw.read_bytes(), oracle)
            watched = work / "observed.c"
            watched.write_bytes(instrumented)
            native(work, cc, sanitizer, raw, b"")
            native(work, cc, sanitizer, watched, expected)
            print(name, expected.decode().strip().replace("\n", " -> "), flush=True)
        for name, text, verdict in variants():
            work = root / name
            work.mkdir()
            raw = verify(work, text, compiler, verdict)
            if raw:
                native(work, cc, sanitizer, raw, b"")
            print(name, *verdict, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
