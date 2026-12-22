"""Observe a genuine displaced fallback and the actual readonly calls in C17."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

from reports import cases, variants


writer_tests = Path(__file__).resolve().parents[1] / "p2003"
sys.path.insert(0, str(writer_tests))
try:
    writer = runpy.run_path(str(writer_tests / "run.py"))
finally:
    sys.path.pop(0)

LOCAL = writer["LOCAL"]
one = writer["one"]


def report_trace(*values):
    pattern = b",".join(b"%u" for _ in values)
    args = b", ".join(b"(unsigned)" + value for value in values)
    return b'    printf("report,' + pattern + b'\\n", ' + args + b');\n'


def inspect(raw, oracle):
    code, expected = writer["observe"](raw, oracle)
    policy = oracle["policy"]
    if policy == "observe":
        return code, expected

    field = str(oracle["index"]).encode()
    permit = one(rb"^        uint8_t \*const " + LOCAL +
                 rb" = &(nl_local_\d+\.f" + field + rb");\n", raw)
    target = re.escape(permit[2])
    peer = re.escape(permit[2][:-1]) + str(1 - oracle["index"]).encode()
    returned = one(rb"^    uint8_t " + LOCAL + rb";\n    \{\n        uint8_t \*const " +
                   permit[1] + rb" = &" + target + rb";\n        \1 = [^\n]+;\n", raw)
    current = one(rb"^    const uint8_t " + LOCAL + rb" = " + target + rb";\n", raw)
    sibling = one(rb"^    const uint8_t " + LOCAL + rb" = " + peer + rb";\n", raw)
    old = one(rb"^    const uint8_t " + LOCAL + rb" = " + returned[1] + rb";\n", raw)
    actual = {"current": current[1], "sibling": sibling[1], "displaced": old[1]}[oracle["origin"]]
    first = one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + actual + rb"\);\n", raw)
    saved = one(rb"^    uint8_t " + LOCAL + rb" = " + first[1] + rb";\n", raw)
    assert returned.end() < current.start() < sibling.start() < old.start() < first.start() < saved.start()
    conversion = one(rb"^    size_t " + LOCAL + rb" = \(\(size_t\)" + saved[1] + rb"\);\n", code)
    op, limit = (b"<", b"150") if oracle["order"] == "less" else (b"==", b"144")
    verdict = one(rb"^    _Bool " + LOCAL + rb" = " + conversion[1] + rb" " + op +
                  rb" \(\(size_t\)UINTMAX_C\(" + limit + rb"\)\);\n", code)
    join = one(rb"^    uint8_t nl_if_(\d+);\n    _Bool nl_condition_\1 = " + verdict[1] +
               rb";\n    if \(nl_condition_\1\) \{\n        nl_if_\1 = " + saved[1] +
               rb";\n    \} else \{\n        nl_if_\1 = ([^;]+);\n"
               rb"    \}\n    uint8_t " + LOCAL + rb" = nl_if_\1;\n", code)
    if policy.endswith("previous"):
        # Use the Copy of this loan's return, even if another byte compares equal.
        assert join[2] == old[1]
    else:
        assert join[2] == f"((uint8_t)UINT8_C({oracle['displaced']}))".encode()
    selected = one(rb"^    uint8_t " + LOCAL + rb" = " + join[3] + rb";\n", code)
    assert conversion.end() <= verdict.start() < join.start() < selected.start()
    output = (oracle["caller_copy"], int(oracle["predicate"]), oracle["selected"])
    labels = (saved[1], verdict[1], selected[1])
    observations = []
    if policy.startswith("handoff"):
        read = one(rb"^    uint8_t " + LOCAL + rb" = (nl_qty_fn_\d+)\(" + selected[1] + rb"\);\n", code)
        copy = one(rb"^    uint8_t " + LOCAL + rb" = " + read[1] + rb";\n", code)
        body = one(rb"^static uint8_t " + read[2] + rb"\(uint8_t " + LOCAL + rb"\)\n\{\n"
                   rb"    uint8_t " + LOCAL + rb" = \1;\n    \(void\)\2;\n", code)
        assert code[body.end():].startswith(b"    return " + body[2] + b";\n}\n")
        assert read[2] != first[2] and code.count(read[2] + b"(") == 2
        assert selected.end() <= read.start() < copy.start()
        observations.append((body.end(), report_trace(body[1], body[2])))
        observations.append((copy.end(), report_trace(*labels, read[1], copy[1])))
        delivered = oracle["delivered"]
        expected += f"report,{delivered},{delivered}\n".encode()
        output += (delivered, delivered)
    else:
        observations.append((selected.end(), report_trace(*labels)))
    expected += ("report," + ",".join(map(str, output)) + "\n").encode()
    for offset, marker in sorted(observations, reverse=True):
        code = code[:offset] + marker + code[offset:]
    return code, expected


def main(compiler, cc, sanitizer):
    verify, native = writer["verify"], writer["native"]
    with TemporaryDirectory(prefix="p2015-") as directory:
        root = Path(directory)
        for name, text, oracle in cases():
            case = root / name
            case.mkdir()
            raw = verify(case, text, compiler, None)
            observed, expected = inspect(raw.read_bytes(), oracle)
            trace = case / "observed.c"
            trace.write_bytes(observed)
            native(case, cc, sanitizer, raw, b"")
            native(case, cc, sanitizer, trace, expected)
            print(name, expected.decode().strip().replace("\n", " -> "), flush=True)
        for name, text, status in variants():
            case = root / name
            case.mkdir()
            raw = verify(case, text, compiler, status)
            if raw:
                native(case, cc, sanitizer, raw, b"")
            print(name, *status, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
