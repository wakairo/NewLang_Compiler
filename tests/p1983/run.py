"""Check a closed inline Change and its ordinary readonly result use."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
from fixtures import positives, variants

tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1957" / "run.py"))
native, run, state = (support[name] for name in ("native", "run", "state"))
descriptor = runpy.run_path(str(tests / "p1718" / "run.py"))
observe_descriptor, one = descriptor["observe"], descriptor["one"]
LOCAL = rb"(nl_local_\d+)"


def observe(raw, oracle):
    index = str(oracle["index"]).encode()
    peer = b"1" if index == b"0" else b"0"
    code = observe_descriptor(raw, index)
    original = one(rb"^    struct \{ uint8_t f0; uint8_t f1; \} " + LOCAL + rb" = [^\n]+;\n", code)
    target = original[1] + rb"\.f" + index
    adjacent = original[1] + rb"\.f" + peer
    loan = one(rb"^        uint8_t \*const " + LOCAL + rb" = &" + target + rb";\n", code)
    store = one(rb"^        " + LOCAL + rb" = \*" + loan[1] + rb";\n"
                rb"        \*" + loan[1] + rb" = nl_local_\d+;\n", code)
    closure = b"    }\n"
    assert code[store.end():].startswith(closure)
    reads = {
        "current": one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", code),
        "sibling": one(rb"^    const uint8_t " + LOCAL + rb" = " + adjacent + rb";\n", code),
        "displaced": one(rb"^    const uint8_t " + LOCAL + rb" = " + store[1] + rb";\n", code),
    }
    old = reads["displaced"]
    actual = reads[oracle["origin"]][1]
    if oracle["alias"]:
        alias = one(rb"^    uint8_t " + LOCAL + rb" = " + actual + rb";\n", code)
        assert alias.start() > old.end()
        actual = alias[1]
    report = one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + actual + rb"\);\n", code)
    result = one(rb"^    uint8_t " + LOCAL + rb" = " + report[1] + rb";\n", code)
    assert old.end() < report.start() < result.start() and code.count(report[2] + b"(") == 2
    helper = one(rb"^static uint8_t " + report[2] + rb"\(uint8_t " + LOCAL + rb"\)\n\{\n"
                 rb"    uint8_t " + LOCAL + rb" = \1;\n"
                 rb"    \(void\)\2;\n", code)
    assert code[helper.end():].startswith(b"    return " + helper[2] + b";\n}\n")

    def trace(label, values):
        formats = b",".join(b"%u" for _ in values)
        args = b", ".join(b"(unsigned)" + value for value in values)
        return b'    printf("' + label + b',' + formats + b'\\n", ' + args + b');\n'

    insertions = [(helper.end(), trace(b"reader", helper.groups())),
                  (result.end(), trace(b"caller", (actual, report[1], result[1])))]
    for position, line in sorted(insertions, reverse=True):
        code = code[:position] + line + code[position:]
    before = ",".join(str(oracle[key]) for key in
                      ("count", "product", "incoming", "displaced", "current", "sibling"))
    value = oracle["formal"]
    wanted = f"{before}\nreader,{value},{oracle['result']}\ncaller,{value},{oracle['result']},{oracle['caller_copy']}\n"
    return code, wanted.encode()


def verify(work, text, compiler, verdict=None):
    source = work / "input.nl"
    source.write_text(text)
    check_status, emit_status, diagnostic = verdict or (0, 0, "")
    tag = f"[{diagnostic}]".encode()
    output = work / "outputs"
    output.mkdir()
    existing, absent = output / "prior.c", output / "absent.c"
    existing.write_bytes(b"/* prior complete C17 */\n")
    previous = state(existing)
    check = run(work, "check", [compiler, "--check", source], check_status)
    assert not check.stdout and (tag in check.stderr if check_status else not check.stderr)
    emitted = run(work, "emit", [compiler, source], emit_status)
    for path in (existing, absent):
        named = run(work, path.stem, [compiler, "--emit-c17-to", path, source], emit_status)
        assert not named.stdout and named.stderr == emitted.stderr
    if emit_status:
        assert not emitted.stdout and tag in emitted.stderr
        assert list(output.iterdir()) == [existing] and state(existing) == previous
        if diagnostic == "NUMERIC-CONVERSION-PRECISION":
            start = text.index("u8(bytes)")
            line = text.count("\n", 0, start) + 1
            column = start - text.rfind("\n", 0, start)
            span = f":{line}:{column}-{line}:{column + len('u8(bytes)')}:".encode()
            assert span in check.stderr
        return None
    assert not emitted.stderr and emitted.stdout == existing.read_bytes() == absent.read_bytes()
    assert set(output.iterdir()) == {existing, absent}
    return existing


def main(compiler, cc, sanitizer):
    for name, text, oracle in positives():
        with TemporaryDirectory(prefix="p1983-") as folder:
            work = Path(folder)
            raw = verify(work, text, compiler)
            observed, expected = observe(raw.read_bytes(), oracle)
            watched = work / "observed.c"
            watched.write_bytes(observed)
            native(work, cc, sanitizer, raw, b"")
            native(work, cc, sanitizer, watched, expected)
            print(name, expected.decode().strip().replace("\n", " -> "), flush=True)
    for name, text, verdict in variants():
        with TemporaryDirectory(prefix="p1983-") as folder:
            work = Path(folder)
            raw = verify(work, text, compiler, verdict)
            if raw:
                native(work, cc, sanitizer, raw, b"")
            print(name, *verdict, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
