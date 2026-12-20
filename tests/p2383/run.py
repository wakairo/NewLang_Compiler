"""Exercise the returned value, real allocation, and same-origin release."""

from hashlib import sha256
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
OBSERVE = HERE.parent / "p2373" / "observe.c"
FROZEN = {
    "one_scalar": "17f04b4d14c43ed4359c43d9a011e8adc38a4844c28b06dc997f6bf5e3dd7668",
    "one_closed_copy": "b21774e9be3b2794d2854290e467f1675c8278b4bdce57196d45a1da1b12a3be",
}


def change(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def verify_value(source, expected):
    return change(source, "    unit\n}", f"    assert(observed == u8({expected}));\n    unit\n}}")


def wide_result(sum_result):
    if sum_result:
        decl = ("struct Measurement { amount: u16, exact: bool }\n"
                "sum Reply { Found(Measurement), NoMemory }\n")
        parameter, result, initial = "input: u16", "Reply", "input"
        missing = "Reply::NoMemory"
        found = "Reply::Found(Measurement { amount: actual, exact: true })"
        caller = """let reply = measure(u16(513));
    let observed = match reply {
        NoMemory => { u8(0) },
        Found(value) => {
            let exact = value@exact;
            let amount = value@amount;
            assert(exact);
            assert(amount == u16(513));
            u8(153)
        },
    };"""
    else:
        decl = parameter = ""
        result, initial = "u8", "u16(153)"
        missing, found = "u8(0)", "u8(actual)"
        caller = "let observed = measure();"
    return f"""{decl}
fn measure({parameter}) -> {result} {{
    let reply = match try_allocate_one<u16>() {{
        None => {{ {missing} }},
        Some(carrier) => {{
            let OneBacking {{ allocation, raw }} = carrier;
            let cell = into_slot<u16>(raw);
            let domain = lifetime_domain();
            let pointer = loan_read(domain) {{ |capability|
                initialize(cell, {initial}, capability)
            }};
            let actual = loan_read(domain) {{ |capability|
                read(ref_from_ptr(read, pointer, capability))
            }};
            let empty = loan_exclusive_read(domain) {{ |end|
                destroy(pointer, end)
            }};
            let recovered = erase_slot<u16>(empty);
            finalize_domain(domain);
            deallocate(allocation, recovered);
            {found}
        }},
    }};
    reply
}}

fn main() -> unit {{
    {caller}
    unit
}}
"""


def scalar_replacement_result(closed, selected):
    source = change(closed, "fn stage_contrast()", "fn stage_contrast(update: bool)")
    source = source.replace("<ContrastDraft>", "<u8>")
    source = change(source, "initialize(empty, ContrastDraft { value: u8(41) }, stable)",
                    "initialize(empty, u8(41), stable)")
    source = change(source, "            let actual = loan_read(life)", """\
            let previous = loan_read(life) { |stable|
                replace(ref_from_ptr(write, p, stable), u8(42))
            };
            assert(previous == u8(41));
            let actual = loan_read(life)""")
    source = change(source, "Present(ContrastDraft) }", "Present(ContrastDraft), Kept(ContrastDraft) }")
    source = change(source, "            ContrastOutcome::Present(actual)", """\
            if (update) {
                let value = actual + u8(1);
                ContrastOutcome::Present(ContrastDraft { value: value })
            } else {
                ContrastOutcome::Kept(ContrastDraft { value: previous })
            }""")
    source = change(source, "stage_contrast();", f"stage_contrast({str(selected).lower()});")
    return change(source, "        Present(actual) => { actual@value },", """\
        Present(actual) => { actual@value },
        Kept(previous) => { previous@value },""")


def observe(compiler, host, sanitizer, root, source, name, expected, backing_type,
            stored, fail):
    directory = root / name
    directory.mkdir()
    path = directory / "input.nl"
    path.write_text(verify_value(source, expected))
    output = directory / "generated.c"
    assert not SUPPORT["success"](compiler, "--contracts=check", "--check", path)
    assert not SUPPORT["success"](compiler, "--contracts=check",
                                  "--emit-c17-to", output, path)
    assert output.read_bytes() == SUPPORT["success"](compiler, "--contracts=check", path)
    flags = list(SUPPORT["STRICT"])
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"))
    executable = directory / "native"
    for optimization in ("-O0", "-O2"):
        SUPPORT["success"](host, *flags, optimization, "-I", directory,
                           f"-DGRANT_TYPE={backing_type}", f"-DLAST_VALUE={stored}",
                           OBSERVE, "-o", executable)
        assert not SUPPORT["success"](executable, str(int(fail)))
    print(f"{name}: result {expected}, one attempt, {'zero' if fail else 'one same-origin'} free(s)",
          flush=True)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2383-") as temporary:
        root = Path(temporary)
        originals = {}
        for name, digest in FROZEN.items():
            source = HERE / (name + ".nl")
            assert sha256(source.read_bytes()).hexdigest() == digest
            directory = root / name
            directory.mkdir()
            SUPPORT["native"](compiler, host, sanitizer, source, directory)
            originals[name] = source.read_text()
        scalar, closed = originals["one_scalar"], originals["one_closed_copy"]
        scalar_tail = "            actual@value\n"
        sum_tail = "            ContrastOutcome::Present(actual)\n"
        for name, source, backing_type, stored, expected in (
            ("scalar", scalar, "uint8_t", 41, 41),
            ("closed-copy", closed, "uint8_t", 41, 41),
            ("wide-copy", wide_result(True), "uint16_t", 513, 153),
            ("wide-scalar", wide_result(False), "uint16_t", 153, 153),
            ("read-add", change(scalar, scalar_tail, "            actual@value + u8(1)\n"),
             "uint8_t", 41, 42),
            ("literal-add", change(scalar, scalar_tail, "            u8(40) + u8(2)\n"),
             "uint8_t", 41, 42),
            ("payload-add", change(closed, sum_tail, """\
            ContrastOutcome::Present(ContrastDraft { value: actual@value + u8(1) })
"""), "uint8_t", 41, 42),
            ("product-if-true", change(closed, sum_tail, """\
            if (actual@value == u8(41)) { ContrastOutcome::Present(actual) }
            else { ContrastOutcome::Missing }
"""), "uint8_t", 41, 41),
            ("product-if-false", change(closed, sum_tail, """\
            if (actual@value == u8(42)) { ContrastOutcome::Present(actual) }
            else { ContrastOutcome::Missing }
"""), "uint8_t", 41, 0),
            ("scalar-replace-if-true", scalar_replacement_result(closed, True), "uint8_t", 42, 43),
            ("scalar-replace-if-false", scalar_replacement_result(closed, False), "uint8_t", 42, 41),
        ):
            for fail in (False, True):
                observe(compiler, host, sanitizer, root, source,
                        f"{name}-{'failure' if fail else 'success'}",
                        0 if fail else expected, backing_type, stored, fail)
        for name, source, diagnostic in (
            ("overflow", change(scalar, scalar_tail, "            actual@value + u8(255)\n"),
             "INTEGER-ARITHMETIC-RANGE"),
            ("lost-grant", change(closed, "deallocate(allocation, full_raw);", ""),
             "P5-SCOPE-OBLIGATION"),
            ("wrong-domain", change(scalar,
                                    "let actual = loan_read(life)",
                                    "let other = lifetime_domain();\n            let actual = loan_read(other)"),
             "ALLOCATED-DOMAIN-MISMATCH"),
            ("escaping-read", change(closed, "read(current)", "current"),
             "P8-EXIT-DEPENDENCY"),
        ):
            path = root / (name + ".nl")
            path.write_text(source)
            directory = root / name
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
