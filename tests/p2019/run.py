"""Check the selected input, actual readonly return, and reported byte."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from reports import cases, variants


tests = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(tests / "p2014"))
try:
    reader = runpy.run_path(str(tests / "p2014" / "run.py"))
finally:
    sys.path.pop(0)

LOCAL = reader["LOCAL"]
copy_from, read_from, reader_trace, trace, one = (
    reader[name] for name in ("copy_from", "read_from", "reader_trace", "trace", "one")
)


def u8_literal(value):
    return rb"\(\(uint8_t\)UINT8_C\(" + str(value).encode() + rb"\)\)"


def choice(code, condition, yes, no):
    return one(
        rb"^    uint8_t nl_if_(\d+);\n    _Bool nl_condition_\1 = " + condition +
        rb";\n    if \(nl_condition_\1\) \{\n        nl_if_\1 = " + yes +
        rb";\n    \} else \{\n        nl_if_\1 = " + no +
        rb";\n    \}\n    uint8_t " + LOCAL + rb" = nl_if_\1;\n", code,
    )


def inspect(raw, oracle):
    index = str(oracle["index"]).encode()
    peer_index = b"1" if index == b"0" else b"0"
    named = oracle["profile"] == "named-late"
    if named:
        code = reader["observe_named"](raw, index, late_descriptor=True)
    else:
        code = reader["observe_inline"](raw, index, early=oracle["profile"] == "direct-early")
    constructor = one(rb"^    struct \{ uint8_t f0; uint8_t f1; \} " + LOCAL + rb" = [^\n]+;\n", code)
    target = constructor[1] + rb"\.f" + index
    peer = constructor[1] + rb"\.f" + peer_index
    permit = one(rb"^        uint8_t \*const " + LOCAL + rb" = &" + target + rb";\n", code)
    exchange = (rb"nl_qty_fn_\d+\(" + permit[1] + rb", nl_local_\d+\);\n" if named else
                rb"\*" + permit[1] + rb";\n        \*" + permit[1] + rb" = nl_local_\d+;\n")
    old = one(rb"^        " + LOCAL + rb" = " + exchange + rb"    \}\n", code)
    current = one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", code)
    sibling = one(rb"^    const uint8_t " + LOCAL + rb" = " + peer + rb";\n", code)
    prior = one(rb"^    const uint8_t " + LOCAL + rb" = " + old[1] + rb";\n", code)
    assert old.end() <= current.start() < sibling.start() < prior.start()
    supplied = {"current": current, "displaced": prior, "sibling": sibling}[oracle["origin"]]
    incoming, start = supplied[1], prior.end()
    if oracle["first_alias"]:
        alias = copy_from(code, incoming)
        assert start < alias.start()
        incoming, start = alias[1], alias.end()
    first = read_from(code, incoming)
    saved = copy_from(code, first[1])
    widened = one(rb"^    size_t " + LOCAL + rb" = \(\(size_t\)" + saved[1] + rb"\);\n", code)
    op, bound = (b"<", b"150") if oracle["op"] == "less" else (b"==", b"144")
    eligible = one(rb"^    _Bool " + LOCAL + rb" = " + widened[1] + b" " + op +
                   rb" \(\(size_t\)UINTMAX_C\(" + bound + rb"\)\);\n", code)
    assert start <= first.start() < saved.start() < widened.start() < eligible.start()

    start = eligible.end()
    retained = None
    if oracle["form"] == "report":
        retained = one(rb"^    _Bool " + LOCAL + rb" = " + eligible[1] + rb";\n", code)
        assert start <= retained.start()
        start = retained.end()
    fallback = prior[1] if oracle["fallback_is_old"] else u8_literal(oracle["fallback"])
    joined = choice(code, eligible[1], saved[1], fallback)
    selected = copy_from(code, joined[2])
    assert start <= joined.start() < selected.start()
    outgoing, start = selected[1], selected.end()
    if oracle["second_alias"]:
        alias = copy_from(code, outgoing)
        assert start < alias.start()
        outgoing, start = alias[1], alias.end()
    second = read_from(code, outgoing)
    returned = copy_from(code, second[1])
    assert start <= second.start() < returned.start()
    assert (first[2] == second[2]) == oracle["repeat"]
    markers = [reader_trace(code, first[2], 1)]
    if oracle["repeat"]:
        assert code.count(first[2] + b"(") == 3
    else:
        assert code.count(first[2] + b"(") == code.count(second[2] + b"(") == 2
        markers.append(reader_trace(code, second[2], 1))

    result, status = returned, eligible
    if retained:
        report = choice(code, retained[1], returned[1], u8_literal(11))
        result, status = copy_from(code, report[2]), retained
        assert returned.end() <= report.start() < result.start()
    end = code.index(b"    return;\n", result.end())
    fields = target.replace(rb"\.", b"."), peer.replace(rb"\.", b".")
    markers.extend((
        (selected.end(), trace(b"select", saved[1], widened[1], eligible[1], selected[1])),
        (returned.end(), trace(b"delivery", outgoing, second[1], returned[1])),
        (end, trace(b"report", status[1], result[1], *fields)),
    ))
    for offset, marker in sorted(markers, reverse=True):
        code = code[:offset] + marker + code[offset:]

    keys = ("bytes", "input", "displaced", "current", "sibling")
    if not named:
        keys = ("count", *keys)
    original = ",".join(str(oracle[key]) for key in keys)
    observed, decision = oracle["observed"], oracle["eligible"]
    selected, returned = oracle["selected"], oracle["returned"]
    lines = (
        original,
        f"read,{observed},{observed}",
        f"select,{observed},{observed},{decision},{selected}",
        f"read,{selected},{returned}",
        f"delivery,{selected},{returned},{returned}",
        f"report,{decision},{oracle['reported']},{oracle['current']},{oracle['sibling']}",
    )
    return code, ("\n".join(lines) + "\n").encode()


def main(compiler, cc, sanitizer):
    verify, native = reader["verify"], reader["native"]
    with TemporaryDirectory(prefix="p2019-") as directory:
        root = Path(directory)
        for name, source, oracle in cases():
            work = root / name
            work.mkdir()
            raw = verify(work, source, compiler)
            watched, expected = inspect(raw.read_bytes(), oracle)
            observed = work / "observed.c"
            observed.write_bytes(watched)
            native(work, cc, sanitizer, raw, b"")
            native(work, cc, sanitizer, observed, expected)
            print(name, expected.decode().strip().replace("\n", " -> "), flush=True)
        for name, source, verdict in variants():
            work = root / name
            work.mkdir()
            raw = verify(work, source, compiler, verdict)
            if raw:
                native(work, cc, sanitizer, raw, b"")
            print(name, *verdict, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
