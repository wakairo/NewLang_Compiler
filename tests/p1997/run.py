"""Pass real read-only field and call results through nominal octet consumers."""

from itertools import product
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1984" / "run.py"))
emit, invoke, native = (support[name] for name in ("emit", "invoke", "native"))

keep = '''fn deliver(value: u8) -> u8 {
    let copied = value;
    copied
}
'''
decode = '''fn decode(encoded: byte) -> u8 {
    let forwarded = encoded;
    let decoded = u8(forwarded);
    decoded
}
'''


def source(origin, form, reverse, selected, sibling):
    fields = ('status', 'level') if reverse else ('level', 'status')
    declaration = 'struct Readout { ' + ', '.join(f'{name}: u8' for name in fields) + ' }\n\n'
    construction = f'    let frame = Readout{{status: u8({sibling}), level: u8({selected})}};\n'
    if origin == 'field':
        producer = ''
        read = construction + '    let selected = frame@level;\n'
        neighbor = '    let neighbor = frame@status;\n'
    else:
        producer = ('fn read_local() -> u8 {\n' + construction +
                    '    let nearby = frame@status;\n'
                    '    let choice = frame@level;\n'
                    '    return choice;\n}\n\n')
        read = '    let selected = read_local();\n'
        neighbor = ''
    codec = {'plain': '    let delivered = deliver(selected);\n',
             'roundtrip': ('    let encoded = byte(selected);\n'
                           '    let forwarded = encoded;\n'
                           '    let decoded = u8(forwarded);\n'
                           '    let delivered = deliver(decoded);\n'),
             'typed-byte': ('    let encoded = byte(selected);\n'
                            '    let forwarded = encoded;\n'
                            '    let delivered = decode(forwarded);\n')}[form]
    declarations = decode if form == 'typed-byte' else keep
    main = ('fn main() -> unit {\n' + read + codec +
            '    let observed = delivered;\n'
            '    let retained = selected;\n' + neighbor +
            '    return unit;\n}\n')
    return declaration + producer + declarations + '\n' + main



def positives():
    for origin, form, (reverse, value, sibling) in product(
        ('field', 'callee'), ('plain', 'roundtrip', 'typed-byte'),
        ((False, 47, 203), (True, 255, 0), (False, 0, 255)),
    ):
        text = source(origin, form, reverse, value, sibling)
        trace = []
        if origin == 'callee':
            trace.append([sibling, value])
        trace.append([value] * (3 if form == 'typed-byte' else 2))
        extra = {'plain': 0, 'roundtrip': 3, 'typed-byte': 2}[form]
        trace.append([value] * (5 + extra) +
                     [sibling if origin == 'field' else value])
        yield f'{origin}-{form}-{value}', text, trace

    explicit = source('callee', 'typed-byte', True, 192, 83).replace(
        "    let forwarded = encoded;\n    let decoded = u8(forwarded);\n    decoded\n",
        "    let decoded = u8(encoded);\n    let result = decoded;\n    return result;\n",
    )
    yield 'explicit-decoder-return', explicit, [[83, 192], [192] * 3, [192] * 8]

    repeated = source('field', 'typed-byte', True, 0, 255).replace(
        "    let neighbor = frame@status;\n",
        "    let neighbor = frame@status;\n"
        "    let next = byte(neighbor);\n"
        "    let second = decode(next);\n    let second_copy = second;\n",
    )
    yield 'different-actuals-same-decoder', repeated, [
        [0] * 3, [255] * 3, [0] * 7 + [255] * 5,
    ]


def annotated(code):
    """Trace runtime scalar carriers at each generated function's actual exit."""
    functions = re.compile(
        rb"^static (?:void|uint8_t) nl_fn_\d+\(([^\n]+)\)\n\{\n(.*?)^}\n",
        re.M | re.S,
    )
    bindings = re.compile(rb"^    const uint8_t (nl_(?:local|call)_\d+) = ", re.M)
    edits = []
    for fn in functions.finditer(code):
        body = fn[2]
        names = re.findall(rb"uint8_t (nl_local_\d+)", fn[1]) + bindings.findall(body)
        assert names and len(set(names)) == len(names)
        ending = re.search(rb"^    return(?: [^;]+)?;\n\Z", body, re.M)
        assert ending
        placeholders = b",".join([b"%u"] * len(names))
        operands = b", ".join(b"(unsigned)" + name for name in names)
        probe = b'    printf("' + placeholders + b'\\n", ' + operands + b");\n"
        edits.append((fn.start(2) + ending.start(), probe))
    assert edits and len(re.findall(rb"^typedef struct .* nl_type_\d+;$", code, re.M)) == 1
    for point, probe in reversed(edits):
        code = code[:point] + probe + code[point:]
    return b"#include <stdio.h>\n" + code


def accept_values(folder, compiler, host, sanitizer, text, values):
    """Accept text and run it with an assertion of each named u8 of main."""
    *_, end = re.finditer(r"^    return unit;$", text, re.M)
    checks = "".join(f"    assert({name} == u8({value}));\n" for name, value in values.items())
    text = text[:end.start()] + checks + text[end.start():]
    native(folder, host, sanitizer, emit(compiler, folder, text, True), b"")


# A loan body may give a plain value (13.8), and a write loan of another field returns
# the displaced value (17.4). Only the conversions in the same main were refused (5.6).
LOANS = {
    "loan_read(selected) { |r| u8(31) }": {"neighbor": 31, "observed": 47},
    "loan_write(frame@status) { |w| replace(w, selected) }": {"neighbor": 203, "observed": 47},
}


def loans():
    field = source('field', 'roundtrip', False, 47, 203)
    for expression, values in LOANS.items():
        text = field.replace("frame@status;\n", expression + ";\n")
        if expression.startswith("loan_write"):
            text = text.replace("    return unit;\n", "    let stored = frame@status;\n    return unit;\n")
            values = {**values, "stored": 47}
        yield expression.split("(")[0], text, values


def refusals():
    field = source('field', 'roundtrip', False, 47, 203)
    decoder = source('callee', 'typed-byte', False, 47, 203)
    yield 'byte-as-u8', field.replace("deliver(decoded)", "deliver(forwarded)"), "P3-TYPE-MISMATCH"
    yield 'u8-as-byte', decoder.replace("decode(forwarded)", "decode(selected)"), "P3-TYPE-MISMATCH"
    yield 'inline-conversion', field.replace("byte(selected)", "byte(usize(47))"), "NUMERIC-CONVERSION-TYPE"
    yield 'usize-as-byte', field.replace(
        "let encoded = byte(selected);",
        "let count = usize(47);\n    let encoded = byte(count);",
    ), "NUMERIC-CONVERSION-TYPE"
    yield 'unregistered-consumer', field.replace("deliver(decoded)", "missing(decoded)"), "P3-UNKNOWN-CALLEE"


def check_refusal(folder, compiler, text, diagnostic):
    path, previous, absent = (folder / n for n in ("input.nl", "existing.c", "absent.c"))
    path.write_text(text)
    payload = b"/* existing complete C17 output */\n"
    previous.write_bytes(payload)
    before = previous.stat()
    for args in (("--check",), (), ("--emit-c17-to", previous), ("--emit-c17-to", absent)):
        run = invoke(compiler, *args, path)
        assert run.returncode == 3 and not run.stdout, run
        assert f"[{diagnostic}]".encode() in run.stderr, run
        after = previous.stat()
        assert (after.st_ino, after.st_mtime_ns, after.st_ctime_ns) == (
            before.st_ino, before.st_mtime_ns, before.st_ctime_ns
        )
        assert previous.read_bytes() == payload and not absent.exists()
        assert set(folder.iterdir()) == {path, previous}


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p1997-typed-consumers-") as temp:
        root = Path(temp)
        for name, text, trace in positives():
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, text, True)
            native(folder, host, sanitizer, code, b"")
            expected = "".join(",".join(map(str, row)) + "\n" for row in trace)
            native(folder, host, sanitizer, annotated(code), expected.encode())
        for name, text, diagnostic in refusals():
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, text, diagnostic)
        for name, text, values in loans():
            folder = root / name
            folder.mkdir()
            accept_values(folder, compiler, host, sanitizer, text, values)
        # The result need not come from the operand.
        unrelated = source('field', 'typed-byte', False, 47, 203).replace(
            "    decoded\n", "    u8(91)\n",
        )
        folder = root / "unrelated-result"
        folder.mkdir()
        accept_values(folder, compiler, host, sanitizer, unrelated, {"observed": 91, "retained": 47})
    print("23 accepted scalar compositions and 5 CHECK refusals")


if __name__ == "__main__":
    main(*sys.argv[1:])
