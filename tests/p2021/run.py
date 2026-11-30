"""Check the emitted initializer order and actual local field Copies."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import positives, refused


tests = Path(__file__).resolve().parents[1]
field = runpy.run_path(str(tests / "p1984/run.py"))
check_refusal = runpy.run_path(str(tests / "p1997/run.py"))["check_refusal"]
native = runpy.run_path(str(tests / "p1957/run.py"))["native"]
one = field["one"]


def decode_operand(expression):
    return re.fullmatch(rb"\(uint8_t\)(nl_local_\d+)", expression)


def observe(raw, oracle):
    body = one(rb"^static uint8_t nl_fn_\d+\(void\)\n\{\n((?s:.*?))^}\n", raw)
    record = one(rb"^    const nl_type_\d+ nl_local_\d+ = \{ ([^}]+)\};$", body[1])
    members = re.findall(rb"\.f([01]) = ([^,]+), ", record[1])
    assert [int(index) for index, _ in members] == oracle["indexes"]
    bindings = list(re.finditer(rb"^    const uint8_t (nl_(?:local|field_value)_\d+) = ([^;]+);\n",
                               body[1], re.M))
    table = {match[1]: match for match in bindings}
    assert len(table) == len(bindings)
    casts = {match[1] for match in bindings if decode_operand(match[2])}
    assert len(casts) == oracle["conversion_count"]

    staged = oracle["form"] == "inline" or oracle["form"].startswith("mixed-")
    previous = 0
    edits, values = [], []
    feeds = []
    for (index, expression), converted, value in zip(members, oracle["converted"],
                                                    oracle["initializers"], strict=True):
        literal = str(value).encode()
        item = table.get(expression)
        assert expression.startswith(b"nl_field_value_") == staged
        if staged or converted:
            assert item and previous <= item.start() < item.end() <= record.start()
            at = body.start(1) + item.end()
            edits.append((at, b'    printf("init,' + index + b',%u\\n", (unsigned)' +
                          expression + b');\n'))
            values.append(b"init," + index + b"," + literal + b"\n")
            previous = item.end()
        if converted:
            decoded = decode_operand(item[2])
            assert decoded
            packed = table[decoded[1]]
            encoded = decode_operand(packed[2])
            assert encoded
            original = table[encoded[1]]
            assert original[2] == literal and original.start() < packed.start() < item.start()
            casts.remove(expression)
            casts.remove(packed[1])
        else:
            assert (item[2] if item else expression) == literal
        feeds.append((int(index), expression.decode()))
    assert not casts
    for offset, marker in sorted(edits, reverse=True):
        raw = raw[:offset] + marker + raw[offset:]
    code, end_values = field["observe"](raw, oracle["target_index"], oracle["selected"],
                                        oracle["sibling"], feeds, aliases=2)
    return code, b"".join(values) + end_values


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2021-") as temp:
        root = Path(temp)
        for name, source, oracle in positives():
            work = root / name
            work.mkdir()
            code = field["emit"](compiler, work, source, True)
            observed, expected = observe(code, oracle)
            for label, content, output in (("raw", code, b""), ("observed", observed, expected)):
                path = work / (label + ".c")
                path.write_bytes(content)
                native(work, host, sanitizer, path, output)
            print(name, expected.decode().strip().replace("\n", " -> "), flush=True)
        for name, source, status in refused():
            work = root / name
            work.mkdir()
            if status[0]:
                check_refusal(work, compiler, source, status[2])
            else:
                field["emit"](compiler, work, source, False)
            print(name, *status, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
