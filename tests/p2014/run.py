"""Check the actual selected byte and both genuine reader invocations."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import controls, positives, variants

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402


tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1957" / "run.py"))
native, run, state = (support[name] for name in ("native", "run", "state"))
inline = runpy.run_path(str(tests / "p1718" / "run.py"))
observe_inline, one = (inline[name] for name in ("observe", "one"))
observe_named = runpy.run_path(str(tests / "p1738" / "run.py"))["observe"]
LOCAL = rb"(nl_local_\d+)"
# These call one function twice alike. tests/p2567/values.py runs them.
SHARED = (
    "direct-early-equal-current-3-index1", "direct-early-less-current-5-index1", "direct-late-less-current-3-index1",
    "inline-late-less-current-3-index0", "named-late-equal-current-5-index1",
)


def trace(label, *values):
    pattern = b",".join(b"%u" for _ in values)
    arguments = b", ".join(b"(unsigned)" + value for value in values)
    return b'    printf("' + label + b"," + pattern + b'\\n", ' + arguments + b");\n"


def copy_from(code, symbol):
    return one(rb"^    uint8_t " + LOCAL + rb" = " + symbol + rb";\n", code)


def read_from(code, actual):
    return one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + actual + rb"\);\n", code)


def reader_trace(code, name, copies):
    start = one(rb"^static uint8_t " + name + rb"\(uint8_t " + LOCAL + rb"\)\n\{\n", code)
    cursor, value = start.end(), start[1]
    end = code.index(b"\n}\n", cursor)
    for _ in range(copies):
        binding = one(rb"^    uint8_t " + LOCAL + rb" = " + value +
                      rb";\n    \(void\)\1;\n", code[cursor:end + 1])
        assert binding.start() == 0
        cursor += binding.end()
        value = binding[1]
    assert code[cursor:].startswith(b"    return " + value + b";\n}\n")
    return cursor, trace(b"read", start[1], value)


def inspect(raw, oracle):
    index = str(oracle["index"]).encode()
    other = b"1" if index == b"0" else b"0"
    named = oracle["profile"] == "named-late"
    code = (observe_named(raw, index, late_descriptor=True) if named
            else observe_inline(raw, index, early=oracle["profile"] == "direct-early"))
    ctor = one(rb"^    struct \{ uint8_t f0; uint8_t f1; \} " + LOCAL + rb" = [^\n]+;\n", code)
    target = ctor[1] + rb"\.f" + index
    loan = one(rb"^        uint8_t \*const " + LOCAL + rb" = &" + target + rb";\n", code)
    exchange = (rb"nl_qty_fn_\d+\(" + loan[1] + rb", nl_local_\d+\);\n" if named
                else rb"\*" + loan[1] + rb";\n        \*" + loan[1] + rb" = nl_local_\d+;\n")
    store = one(rb"^        " + LOCAL + rb" = " + exchange + rb"    \}\n", code)
    current = one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", code)
    sibling = one(rb"^    const uint8_t " + LOCAL + rb" = " + ctor[1] + rb"\.f" + other + rb";\n", code)
    displaced = one(rb"^    const uint8_t " + LOCAL + rb" = " + store[1] + rb";\n", code)
    assert store.end() <= current.start() < sibling.start() < displaced.start()
    actual = {"current": current, "displaced": displaced, "sibling": sibling}[oracle["origin"]][1]
    prior = displaced.end()
    if oracle["first_alias"]:
        alias = copy_from(code, actual)
        assert prior <= alias.start()
        actual, prior = alias[1], alias.end()
    first = read_from(code, actual)
    saved = copy_from(code, first[1])
    widened = one(rb"^    size_t " + LOCAL + rb" = \(\(size_t\)" + saved[1] + rb"\);\n", code)
    assert prior <= first.start() < saved.start() < widened.start()
    op, limit = (b"<", b"150") if oracle["order"] == "less" else (b"==", b"151")
    verdict = one(rb"^    _Bool " + LOCAL + rb" = " + widened[1] + rb" " + op +
                  rb" \(\(size_t\)UINTMAX_C\(" + limit + rb"\)\);\n", code)
    choice = one(rb"^    uint8_t nl_if_(\d+);\n    _Bool nl_condition_\1 = " + verdict[1] +
                 rb";\n    if \(nl_condition_\1\) \{\n        nl_if_\1 = " + saved[1] +
                 rb";\n    \} else \{\n        nl_if_\1 = \(\(uint8_t\)UINT8_C\(79\)\);\n"
                 rb"    \}\n    uint8_t " + LOCAL + rb" = nl_if_\1;\n", code)
    selected = copy_from(code, choice[2])
    assert widened.end() <= verdict.start() < choice.start() < selected.start()
    markers = [
        reader_trace(code, first[2], 1),
        (selected.end(), trace(b"choose", saved[1], widened[1], verdict[1], selected[1])),
    ]
    wanted = [f"read,{oracle['observed']},{oracle['observed']}",
              f"choose,{oracle['observed']},{oracle['observed']},{oracle['predicate']},{oracle['selected']}"]
    if oracle["forward"]:
        outgoing, prior = selected[1], selected.end()
        if oracle["second_alias"]:
            alias = copy_from(code, selected[1])
            assert prior <= alias.start()
            outgoing, prior = alias[1], alias.end()
        second = read_from(code, outgoing)
        stored = copy_from(code, second[1])
        assert prior <= second.start() < stored.start()
        assert (first[2] == second[2]) == oracle["repeat"]
        if oracle["repeat"]:
            assert code.count(first[2] + b"(") == 3
        else:
            assert code.count(first[2] + b"(") == code.count(second[2] + b"(") == 2
            markers.append(reader_trace(code, second[2], 2))
        markers.append((stored.end(), trace(b"delivered", outgoing, second[1], stored[1])))
        wanted.extend((f"read,{oracle['actual']},{oracle['result']}",
                       f"delivered,{oracle['actual']},{oracle['result']},{oracle['result']}"))
    else:
        assert code.count(first[2] + b"(") == 2

    for offset, marker in sorted(markers, reverse=True):
        code = code[:offset] + marker + code[offset:]
    keys = ("bytes", "input", "displaced", "current", "sibling")
    if not named:
        keys = ("count", *keys)
    original = ",".join(str(oracle[key]) for key in keys)
    return code, ("\n".join((original, *wanted)) + "\n").encode()


def verify(work, source, compiler, verdict=(0, 0, None)):
    path = work / "input.nl"
    path.write_text(source)
    check_status, emit_status, diagnostic = verdict
    tag = f"[{diagnostic}]".encode()
    destination = work / "output"
    destination.mkdir()
    old, absent = destination / "prior.c", destination / "absent.c"
    old.write_bytes(b"/* prior complete C17 output */\n")
    before = state(old)
    checked = run(work, "check", [compiler, "--check", path], check_status)
    assert not checked.stdout and (tag in checked.stderr if check_status else not checked.stderr)
    emitted = run(work, "emit", [compiler, path], emit_status)
    for target in (old, absent):
        named = run(work, target.stem, [compiler, "--emit-c17-to", target, path], emit_status)
        assert not named.stdout and named.stderr == emitted.stderr
    if emit_status:
        assert not emitted.stdout and tag in emitted.stderr
        assert set(destination.iterdir()) == {old} and state(old) == before
        return None
    assert not emitted.stderr and emitted.stdout == old.read_bytes() == absent.read_bytes()
    assert set(destination.iterdir()) == {old, absent}
    return old


def main(compiler, cc, sanitizer):
    with TemporaryDirectory(prefix="p2014-") as directory:
        work, mine = Path(directory), turns()
        for cases in (positives(), controls()):
            for name, source, oracle in cases:
                if name in SHARED or not mine():
                    continue
                case = work / name
                case.mkdir()
                raw = verify(case, source, compiler)
                native(case, cc, sanitizer, raw, b"")
                observed = case / "observed.c"
                content, wanted = inspect(raw.read_bytes(), oracle)
                observed.write_bytes(content)
                native(case, cc, sanitizer, observed, wanted)
                print(name, wanted.decode().strip().replace("\n", " -> "), flush=True)
        for name, source, verdict in variants():
            if not mine():
                continue
            case = work / name
            case.mkdir()
            raw = verify(case, source, compiler, verdict)
            if raw:
                native(case, cc, sanitizer, raw, b"")
            print(name, *verdict, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
