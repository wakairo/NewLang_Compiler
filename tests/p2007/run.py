"""Check the genuine post-loan value and its downstream runtime use."""

from contextlib import nullcontext
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import positives, refused


tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1957" / "run.py"))
native, run, state = (support[name] for name in ("native", "run", "state"))
descriptor = runpy.run_path(str(tests / "p1718" / "run.py"))
observe_descriptor, one = (descriptor[name] for name in ("observe", "one"))
LOCAL = rb"(nl_local_\d+)"


def observe(raw, oracle):
    index = str(oracle["index"]).encode()
    peer = b"1" if index == b"0" else b"0"
    code = observe_descriptor(raw, index)
    original = one(rb"^    struct \{ uint8_t f0; uint8_t f1; \} " + LOCAL + rb" = [^\n]+;\n", code)
    target = original[1] + rb"\.f" + index
    loan = one(rb"^        uint8_t \*const " + LOCAL + rb" = &" + target + rb";\n", code)
    store = one(rb"^        " + LOCAL + rb" = \*" + loan[1] + rb";\n"
                rb"        \*" + loan[1] + rb" = nl_local_\d+;\n    \}\n", code)
    observed = {
        "current": one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", code),
        "sibling": one(rb"^    const uint8_t " + LOCAL + rb" = " + original[1] + rb"\.f" + peer + rb";\n", code),
        "displaced": one(rb"^    const uint8_t " + LOCAL + rb" = " + store[1] + rb";\n", code),
    }
    actual = observed[oracle["origin"]][1]
    prior = observed["displaced"].end()
    assert store.end() <= observed["current"].start() < observed["sibling"].start() < prior
    if oracle["alias"]:
        alias = one(rb"^    uint8_t " + LOCAL + rb" = " + actual + rb";\n", code)
        assert prior <= alias.start()
        actual, prior = alias[1], alias.end()
    read = one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + actual + rb"\);\n", code)
    saved = one(rb"^    uint8_t " + LOCAL + rb" = " + read[1] + rb";\n", code)
    widen = one(rb"^    size_t " + LOCAL + rb" = \(\(size_t\)" + saved[1] + rb"\);\n", code)
    assert prior <= read.start() < saved.start() < widen.start() and code.count(read[2] + b"(") == 2
    reader = one(rb"^static uint8_t " + read[2] + rb"\(uint8_t " + LOCAL + rb"\)\n\{\n"
                 rb"    uint8_t " + LOCAL + rb" = \1;\n    \(void\)\2;\n", code)
    assert code[reader.end():].startswith(b"    return " + reader[2] + b";\n}\n")

    form = oracle["form"]
    argument, c_type = widen[1], b"size_t"
    test = None
    if form != "value":
        operator, bound = (b"==", b"167") if form == "branch-equal" else (b"<", b"180")
        test = one(rb"^    _Bool " + LOCAL + rb" = " + widen[1] + rb" " + operator +
                   rb" \(\(size_t\)UINTMAX_C\(" + bound + rb"\)\);\n", code)
        assert widen.end() <= test.start()
        argument, c_type = test[1], b"_Bool"
        if form.startswith("branch-"):
            branch = one(rb"^    uint8_t nl_if_(\d+);\n    _Bool nl_condition_\1 = " + test[1] +
                         rb";\n    if \(nl_condition_\1\) \{\n        nl_if_\1 = " + saved[1] +
                         rb";\n    \} else \{\n        nl_if_\1 = \(\(uint8_t\)UINT8_C\(61\)\);\n    \}\n"
                         rb"    uint8_t " + LOCAL + rb" = nl_if_\1;\n", code)
            assert test.end() <= branch.start()
            argument, c_type = branch[2], b"uint8_t"
    used = one(rb"^    " + c_type + rb" " + LOCAL + rb" = " + argument + rb";\n", code)

    observation = (actual, read[1], saved[1], widen[1], test[1] if test else b"2", used[1])
    output = b'    printf("use,%u,%u,%u,%u,%u,%u\\n", ' + b", ".join(
        b"(unsigned)" + value for value in observation) + b");\n"
    read_output = (b'    printf("reader,%u,%u\\n", (unsigned)' + reader[1] +
                   b", (unsigned)" + reader[2] + b");\n")
    for offset, snippet in sorted(((reader.end(), read_output), (used.end(), output)), reverse=True):
        code = code[:offset] + snippet + code[offset:]
    original_values = ",".join(str(oracle[key]) for key in
                               ("count", "bytes", "input", "displaced", "current", "sibling"))
    result, truth, expected = oracle["result"], oracle["predicate"], oracle["used"]
    wanted = (f"{original_values}\nreader,{result},{result}\n"
              f"use,{result},{result},{result},{result},{2 if truth is None else truth},{expected}\n")
    return code, wanted.encode()


def verify(work, source, compiler, verdict):
    path = work / "input.nl"
    path.write_text(source)
    check_status, emit_status, diagnostic = verdict or (0, 0, "")
    tag = f"[{diagnostic}]".encode()
    destination = work / "output"
    destination.mkdir()
    old, absent = destination / "prior.c", destination / "absent.c"
    old.write_bytes(b"/* prior complete C17 output */\n")
    before = state(old)
    check = run(work, "check", [compiler, "--check", path], check_status)
    assert not check.stdout and (tag in check.stderr if check_status else not check.stderr)
    emitted = run(work, "emit", [compiler, path], emit_status)
    for file in (old, absent):
        named = run(work, file.stem, [compiler, "--emit-c17-to", file, path], emit_status)
        assert not named.stdout and named.stderr == emitted.stderr
    if emit_status:
        assert not emitted.stdout and tag in emitted.stderr
        assert list(destination.iterdir()) == [old] and state(old) == before
        return None
    assert not emitted.stderr and emitted.stdout == old.read_bytes() == absent.read_bytes()
    assert set(destination.iterdir()) == {old, absent}
    return old


def main(compiler, cc, sanitizer, record=None):
    directory = TemporaryDirectory(prefix="p2007-") if record is None else nullcontext(record)
    with directory as path:
        root = Path(path)
        for name, source, oracle in positives():
            work = root / name
            work.mkdir(parents=True)
            raw = verify(work, source, compiler, None)
            instrumented, expected = observe(raw.read_bytes(), oracle)
            watched = work / "observed.c"
            watched.write_bytes(instrumented)
            native(work, cc, sanitizer, raw, b"")
            native(work, cc, sanitizer, watched, expected)
            print(name, expected.decode().strip().replace("\n", " -> "), flush=True)
        for name, source, verdict in refused():
            if name == "inline-conversion":
                verdict = (3, 3, "P5-EXPRESSION-UNSUPPORTED")
            work = root / name
            work.mkdir()
            verify(work, source, compiler, verdict)
            print(name, *verdict, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
