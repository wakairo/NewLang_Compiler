"""Exercise ordinary source, genuine checked values, and strict emitted C."""

from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
BASE = (HERE / "reading.nl").read_text()
MIDDLE_U8 = (HERE / "middle_u8.nl").read_text()
EXCLUSIVE_FORMAL = MIDDLE_U8.replace("<T>", "<exclusive>").replace(
    "reading: T }", "reading: exclusive }"
)
MIDDLE_U8_CASES = {
    "middle_u8": MIDDLE_U8,
    "into_slot_family": MIDDLE_U8.replace("Meter", "into_slot"),
    "exclusive_formal": EXCLUSIVE_FORMAL,
    "into_slot_pattern_rhs": MIDDLE_U8.replace("second", "into_slot"),
    "erase_slot_initializer": MIDDLE_U8.replace("input", "erase_slot"),
    "ref_from_ptr_field": re.sub(r"\bbase\b", "ref_from_ptr", MIDDLE_U8),
}
PATTERN = "let Reading<byte>{reserve, active} = wire;"
RAW = "    let bits = u8(143);\n"
OCTET = "    let octet = byte(bits);\n"
PRODUCER = RAW + OCTET
REGULAR = "    let sample = Reading<u8>{reserve: u8(19), active: u8(71)};\n"
INPUT = "    let input = u8(42);\n"


def run(*args, status=0):
    result = subprocess.run(args, capture_output=True, timeout=45)
    assert result.returncode == status, (args, result.returncode, result.stderr)
    return result


def observe_c(code, origins, fields, producer):
    # The ordinary body constructs a temporary, and then binds it.
    constructor = (r"const nl_type_(\d+) (?:(nl_product_\d+) = \{[^;]+;\n"
                   r"    const nl_type_\1 (?=nl_local_\d+ = \2;))?(nl_local_\d+) = [^;]+;")
    matches = list(re.finditer(constructor, code))
    assert len(matches) == len(origins)
    additions = {}
    for node, origin in zip(matches, origins):
        held = node[3]
        type_id, _, size, alignment, first, second = origin
        assert int(node[1]) == type_id
        assert f"sizeof(nl_type_{type_id}) == {size}" in code
        assert f"_Alignof(nl_type_{type_id}) == {alignment}" in code
        additions[node.end()] = (
            f"\n    assert({held}.f0 == {first} && {held}.f1 == {second});"
        )
    if fields:
        received = list(re.finditer(r"const uint8_t (nl_local_\d+) = nl_(?:destructure|pattern)_\d+\.f[01];", code))
        assert len(received) == len(fields)
        for node, (_, value) in zip(received, fields):
            copied = list(re.finditer(rf"const uint8_t (nl_local_\d+) = {node[1]};", code))
            assert len(copied) == 1
            additions[copied[0].end()] = f"\n    assert({copied[0][1]} == {value});"
    if producer is not None:
        octet = re.search(r"const uint8_t (nl_local_\d+) = \(uint8_t\)nl_local_\d+;", code)
        assert octet
        capture = re.search(rf"const uint8_t (nl_(?:field_value|member)_\d+) = {octet[1]};", code)
        assert capture
        additions[capture.end()] = f"\n    assert({octet[1]} == {producer} && {capture[1]} == {producer});"
    for at, addition in sorted(additions.items(), reverse=True):
        code = code[:at] + addition + code[at:]
    return "#include <assert.h>\n" + code


def cases():
    yield "both_byte", BASE, [(19, 71), (29, 143)], [("u8", 29), ("byte", 143)], 143, 1
    yield "both_u8", BASE.replace(PATTERN, "let Reading<u8>{reserve, active} = sample;"), [
        (19, 71), (29, 143)
    ], [("u8", 19), ("u8", 71)], 143, 0
    yield "byte", BASE.replace(REGULAR, ""), [(29, 143)], [("u8", 29), ("byte", 143)], 143, 0
    same = BASE.replace(PRODUCER, "").replace("Reading<byte>", "Reading<u8>").replace("active: octet", "active: u8(255)")
    yield "same_argument", same, [(19, 71), (29, 255)], [("u8", 29), ("u8", 255)], None, 1
    for name, source in MIDDLE_U8_CASES.items():
        yield name, source, [(9, 28), (42, 101)], [("u8", 42), ("u8", 101)], None, 1
    middle = BASE.replace(REGULAR, REGULAR + INPUT).replace("reserve: u8(29)", "reserve: input")
    yield "middle_mixed", middle, [(19, 71), (42, 143)], [("u8", 42), ("byte", 143)], 143, 1
    earlier = BASE.replace(RAW, RAW + "    let decoy = u8(73);\n").replace("reserve: u8(19)", "reserve: decoy")
    yield "earlier_byte", earlier, [(73, 71), (29, 143)], [("u8", 29), ("byte", 143)], 143, 1
    named_byte = BASE.replace("bits", "try_allocate_one").replace("octet", "ref_from_ptr")
    yield "contextual_byte_locals", named_byte, [(19, 71), (29, 143)], [("u8", 29), ("byte", 143)], 143, 1
    renamed = BASE.replace(REGULAR, "").replace("Reading<T> { reserve: u8, active: T }",
        "Frame<Scalar> { payload: Scalar, tag: u8 }").replace("Reading<byte>", "Frame<byte>").replace(
        "active", "payload").replace("reserve", "tag")
    yield "renamed", renamed, [(143, 29)], [("u8", 29), ("byte", 143)], 143, 0
    # A conversion takes any earlier binding (5.6), also with another construction between them.
    late = BASE.replace(OCTET, "").replace(REGULAR, REGULAR + OCTET)
    yield "late_byte", late, [(19, 71), (29, 143)], [("u8", 29), ("byte", 143)], 143, 1
    yield "unused", BASE.split("fn main()", 1)[0] + "fn main() -> unit { unit }\n", [], [], None, None


def check_positives(folder, compiler, probe, host, sanitizer):
    flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    for name, text, values, fields, producer, matched in cases():
        source = folder / f"{name}.nl"
        source.write_text(text)
        checked = run(compiler, "--check", source)
        assert not checked.stdout and not checked.stderr
        actual = run(probe, "observe", source).stdout.decode().splitlines()
        origins = [tuple(map(int, line.split()[1:])) for line in actual if line.startswith("original ")]
        observed = [(tag, int(value)) for _, tag, value in
                    (line.split() for line in actual if line.startswith("copy "))]
        assert [entry[4:] for entry in origins] == values
        assert observed == fields
        if len(origins) == 2:
            assert origins[0][1] != origins[1][1], "each original has independent storage"
            same_argument = name == "same_argument" or name in MIDDLE_U8_CASES
            assert (origins[0][0] == origins[1][0]) == same_argument
        if matched is not None:
            assert f"pattern {origins[matched][0]}" in actual
        generated = run(compiler, source).stdout
        pristine = folder / "pristine.c"
        run(compiler, "--emit-c17-to", pristine, source)
        assert pristine.read_bytes() == generated
        observer = folder / "observer.c"
        observer.write_text(observe_c(generated.decode(), origins, fields, producer))
        executable = folder / "native"
        for opt in ("-O0", "-O2"):
            for code in (pristine, observer):
                run(host, *flags, opt, code, "-o", executable)
                execution = run(executable)
                assert not execution.stdout and not execution.stderr
        print(f"{name} typed Copy {observed}, checked originals {origins}", flush=True)


def check_negatives(folder, compiler):
    same_layout_and_values = BASE.replace("u8(143)", "u8(71)").replace("u8(29)", "u8(19)")
    late_u8 = MIDDLE_U8.replace(INPUT, "").replace(
        "    let Meter<u8>{base, reading} = second;", INPUT + "    let Meter<u8>{base, reading} = second;"
    )
    unbound_type = EXCLUSIVE_FORMAL.replace(
        "Meter<u8>{base: u8(9)", "Meter<exclusive>{base: u8(9)"
    )
    for name, text, diagnostic in (
        ("wrong_instance", same_layout_and_values.replace(PATTERN, PATTERN.replace("<byte>", "<u8>")), "P5-DESTRUCTURE-TYPE"),
        ("field_type", BASE.replace("active: octet", "active: bits"), "P5-FIELD-TYPE"),
        ("wrong_arity", BASE.replace("Reading<u8>{", "Reading<u8, byte>{"), "NOMINAL-ARITY"),
        ("unknown_argument", BASE.replace("Reading<u8>{", "Reading<Other>{"), "P3-UNKNOWN-TYPE"),
        ("duplicate_declaration", "struct main<T> { a: u8, b: T }\nfn main() -> unit { unit }\n", "P11-DUPLICATE-FUNCTION"),
        ("unknown_unused", "struct Foo<T> { a: u8, b: Missing }\nfn main() -> unit { unit }\n", "P3-UNKNOWN-TYPE"),
        ("duplicate_unused", "struct Foo<T> { a: u8, a: T }\nfn main() -> unit { unit }\n", "NOMINAL-DUPLICATE-FIELD"),
        ("missing_pattern", BASE.replace("{reserve, active} = wire", "{active} = wire").replace("    let reserve_copy = reserve;\n", ""), "P5-AGGREGATE-FIELD-COUNT"),
        ("wider_wrong_field", BASE.replace("Reading<u8>{", "Reading<usize>{"), "P5-FIELD-TYPE"),
        ("other_argument", BASE.replace("Reading<u8>{", "Reading<bool>{"), "NOMINAL-ARGUMENT-PROFILE"),
        ("shadowed_producer", BASE.replace(PRODUCER, "    let byte = u8(1);\n" + PRODUCER), "P10-RESERVED-NAME"),
        ("shadowed_function", "fn wrap(bits: u8) -> byte { byte(bits) }\n" + BASE.replace(
            PRODUCER, "    let wrap = u8(1);\n" + PRODUCER.replace("byte(bits)", "wrap(bits)")), "P3-NOT-CALLABLE"),
        ("unavailable_u8", late_u8, "P3-UNKNOWN-BINDING"),
        ("byte_as_u8", BASE.replace("reserve: u8(29)", "reserve: octet"), "P5-FIELD-TYPE"),
        ("unavailable_byte_source", BASE.replace(PRODUCER, OCTET + RAW), "P3-UNKNOWN-BINDING"),
        ("unbound_exclusive_argument", unbound_type, "P3-UNKNOWN-TYPE"),
        ("unbound_contextual_rhs", MIDDLE_U8.replace("= second;", "= into_slot;"), "P3-UNKNOWN-BINDING"),
        ("operation_missing_type", MIDDLE_U8.replace("base: input,", "base: into_slot(input),"), "ALLOCATED-CALL-TYPE"),
    ):
        source = folder / f"{name}.nl"
        source.write_text(text)
        target = folder / f"{name}.c"
        target.write_bytes(b"prior\n")
        initial = target.stat()
        absent = folder / "absent.c"
        for args in (("--check",), (), ("--emit-c17-to", target), ("--emit-c17-to", absent)):
            result = run(compiler, *args, source, status=3)
            assert not result.stdout and f"[{diagnostic}]".encode() in result.stderr
        final = target.stat()
        assert target.read_bytes() == b"prior\n" and not absent.exists()
        assert (initial.st_ino, initial.st_mtime_ns, initial.st_ctime_ns) == (
            final.st_ino, final.st_mtime_ns, final.st_ctime_ns
        )
        print(f"{name} refused at {diagnostic}; output preserved", flush=True)


if __name__ == "__main__":
    compiler, probe, host, sanitizer = sys.argv[1:]
    with TemporaryDirectory(prefix="p2119-") as temp:
        directory = Path(temp)
        check_positives(directory, compiler, probe, host, sanitizer)
        check_negatives(directory, compiler)
