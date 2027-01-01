"""Observe the original, its post-loan Copy and the caller's actual use."""

from contextlib import nullcontext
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


def trace(label, values):
    pattern = b",".join(b"%u" for _ in values)
    arguments = b", ".join(b"(unsigned)" + value for value in values)
    return b'    printf("' + label + b"," + pattern + b'\\n", ' + arguments + b");\n"


def observe(raw, expected):
    field = str(expected["index"]).encode()
    peer = b"1" if field == b"0" else b"0"
    named = expected["profile"] == "named-late"
    code = (observe_named(raw, field, late_descriptor=True) if named
            else observe_inline(raw, field, early=expected["profile"] == "direct-early"))
    keys = ("bytes", "input", "displaced", "current", "sibling")
    if not named:
        keys = ("count", *keys)
    output = ",".join(str(expected[key]) for key in keys) + "\n"
    form = expected["form"]
    if form == "writer":
        return code, output.encode()

    ctor = one(rb"^    struct \{ uint8_t f0; uint8_t f1; \} " + LOCAL + rb" = [^\n]+;\n", code)
    root = ctor[1]
    target = root + rb"\.f" + field
    loan = one(rb"^        uint8_t \*const " + LOCAL + rb" = &" + target + rb";\n", code)
    exchange = (rb"nl_qty_fn_\d+\(" + loan[1] + rb", nl_local_\d+\);\n" if named
                else rb"\*" + loan[1] + rb";\n        \*" + loan[1] + rb" = nl_local_\d+;\n")
    store = one(rb"^        " + LOCAL + rb" = " + exchange + rb"    \}\n", code)
    current = one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", code)
    sibling = one(rb"^    const uint8_t " + LOCAL + rb" = " + root + rb"\.f" + peer + rb";\n", code)
    old = one(rb"^    const uint8_t " + LOCAL + rb" = " + store[1] + rb";\n", code)
    assert store.end() <= current.start() < sibling.start() < old.start()
    actual = {"current": current, "displaced": old, "sibling": sibling}[expected["origin"]][1]
    prior = old.end()
    if expected["alias"]:
        alias = one(rb"^    uint8_t " + LOCAL + rb" = " + actual + rb";\n", code)
        assert prior <= alias.start()
        actual, prior = alias[1], alias.end()
    read = one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + actual + rb"\);\n", code)
    saved = one(rb"^    uint8_t " + LOCAL + rb" = " + read[1] + rb";\n", code)
    assert prior <= read.start() < saved.start() and code.count(read[2] + b"(") == 2
    function = one(rb"^static uint8_t " + read[2] + rb"\(uint8_t " + LOCAL + rb"\)\n\{\n"
                   rb"    uint8_t " + LOCAL + rb" = \1;\n    \(void\)\2;\n", code)
    assert code[function.end():].startswith(b"    return " + function[2] + b";\n}\n")
    value = expected["result"]
    output += f"reader,{value},{value}\n"
    markers = [(function.end(), trace(b"reader", function.groups()))]
    if form == "reader":
        markers.append((saved.end(), trace(b"caller", (actual, read[1], saved[1]))))
        output += f"caller,{value},{value},{value}\n"
    else:
        offset, use = observe_use(code, saved, actual, read, expected)
        markers.append((offset, use))
        predicate = expected["predicate"]
        output += f"use,{value},{value},{value},{value},{2 if predicate is None else predicate},{expected['used']}\n"
    for offset, marker in sorted(markers, reverse=True):
        code = code[:offset] + marker + code[offset:]
    return code, output.encode()


def observe_use(code, saved, actual, read, expected):
    expanded = one(rb"^    size_t " + LOCAL + rb" = \(\(size_t\)" + saved[1] + rb"\);\n", code)
    assert saved.end() <= expanded.start()
    form = expected["form"]
    argument, c_type, prior = expanded[1], b"size_t", expanded.end()
    truth = b"2"
    if form != "value":
        op, bound = (b"==", b"155") if form == "branch-equal" else (b"<", b"156")
        condition = one(rb"^    _Bool " + LOCAL + rb" = " + expanded[1] + rb" " + op +
                        rb" \(\(size_t\)UINTMAX_C\(" + bound + rb"\)\);\n", code)
        assert prior <= condition.start()
        truth = condition[1]
        argument, c_type, prior = truth, b"_Bool", condition.end()
    if form.startswith("branch-"):
        selected = one(rb"^    uint8_t nl_if_(\d+);\n    _Bool nl_condition_\1 = " + truth +
                       rb";\n    if \(nl_condition_\1\) \{\n        nl_if_\1 = " + saved[1] +
                       rb";\n    \} else \{\n        nl_if_\1 = \(\(uint8_t\)UINT8_C\(69\)\);\n"
                       rb"    \}\n    uint8_t " + LOCAL + rb" = nl_if_\1;\n", code)
        assert prior <= selected.start()
        argument, c_type, prior = selected[2], b"uint8_t", selected.end()
    final_copy = one(rb"^    " + c_type + rb" " + LOCAL + rb" = " + argument + rb";\n", code)
    assert prior <= final_copy.start()
    return final_copy.end(), trace(b"use", (actual, read[1], saved[1], expanded[1], truth, final_copy[1]))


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


def main(compiler, cc, sanitizer, record=None):
    scope = TemporaryDirectory(prefix="p2011-") if record is None else nullcontext(record)
    mine = turns()
    with scope as directory:
        work = Path(directory)
        for cases in (positives(), controls()):
            for name, source, expected in cases:
                if not mine():
                    continue
                case = work / name
                case.mkdir(parents=True)
                raw = verify(case, source, compiler)
                native(case, cc, sanitizer, raw, b"")
                watched = case / "observed.c"
                code, stdout = observe(raw.read_bytes(), expected)
                watched.write_bytes(code)
                native(case, cc, sanitizer, watched, stdout)
                print(name, stdout.decode().strip().replace("\n", " -> "), flush=True)
        for name, source, verdict in variants():
            if not mine():
                continue
            case = work / name
            case.mkdir(parents=True)
            raw = verify(case, source, compiler, verdict)
            if raw:
                native(case, cc, sanitizer, raw, b"")
            print(name, *verdict, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
