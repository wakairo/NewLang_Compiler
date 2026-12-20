"""Check exact-layout scalar grants with the ordinary frontend and C17 CLI."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))


def change(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def scalar(source, type_name, old, new):
    return (source.replace("<u16>", f"<{type_name}>")
            .replace("u16(257)", f"{type_name}({old})")
            .replace("u16(513)", f"{type_name}({new})"))


def mixed_origins():
    source = (HERE.parent / "p2356" / "mixed.nl").read_text()
    return (source.replace("struct Tiny { amount: u8 }\n", "")
            .replace("<Tiny>", "<u16>")
            .replace("Tiny { amount: u8(31) }", "u16(257)")
            .replace("Tiny { amount: u8(47) }", "u16(513)")
            .replace("old2@amount == u8(31)", "old2 == u16(257)")
            .replace("observed2@amount == u8(47)", "observed2 == u16(513)"))


def converted(u16, target, first, second):
    source = (u16.replace("<u16>", f"<{target}>")
              .replace("let life =", "let octet = u8(129);\n            let life =")
              .replace("empty, u16(257)", f"empty, {first}")
              .replace("actual, u16(513)", f"actual, {second}"))
    if target == "byte":
        return (source.replace("assert(old == u16(257));", """let initial = u8(old);
            let current = u8(observed);
            let again = u8(direct);
            assert(initial == u8(129));""")
                .replace("observed == u16(513)", "current == u8(251)")
                .replace("direct == observed", "again == current"))
    return source.replace("u16(257)", f"{target}(129)").replace("u16(513)", f"{target}(251)")


def conversions(u16):
    byte = converted(u16, "byte", "byte(octet)", "byte(u8(251))")
    yield "byte", byte, "uint8_t", 251
    yield "nested", change(byte, "u8(direct)", "u8(byte(u8(direct)))"), "uint8_t", 251
    direct = change(byte, "read(ref_from_ptr(read, p, stable))",
                    "u8(read(ref_from_ptr(read, p, stable)))")
    yield "direct-read", change(direct, "u8(direct)", "direct"), "uint8_t", 251
    yield "quantity", change(byte, "byte(octet)", "byte(u8(usize(octet)))"), "uint8_t", 251
    wide = converted(u16, "u16", "u16(octet)", "u16(u8(251))")
    yield "widen", wide, "uint16_t", 251
    yield "signed-wide", converted(u16, "i32", "i32(octet)", "i32(u8(251))"), "int32_t", 251
    unit = ((HERE / "r4.nl").read_text().replace("<u8>", "<unit>")
            .replace("u8(1)", "unit").replace("u8(2)", "unit"))
    yield "unit", unit, "uint8_t", 0
    block = unit.replace("empty, unit,", "empty, { unit },").replace(
        "actual, unit)", "actual, { unit })")
    yield "unit-block", block, "uint8_t", 0
    bound = change(unit, "initialize(empty, unit, stable)",
                   "let incoming = { unit };\n                initialize(empty, incoming, stable)")
    yield "bound-unit", bound, "uint8_t", 0
    store = change(change(unit, "let old =", "let stored ="),
                   "replace(actual, unit)", "store(actual, unit)")
    store = change(store, "            let observed", """            loan_read(life) { |stable|
                store(ref_from_ptr(write, q, stable), stored)
            };
            let observed""")
    yield "store-unit-result", store, "uint8_t", 0



def positives(u16):
    yield from conversions(u16)
    yield "u8-values", scalar(u16, "u8", 1, 2), "uint8_t", 2
    direct = change(
        u16,
        """                let actual = ref_from_ptr(write, q, stable);
                replace(actual, u16(513))""",
        """                let incoming = u16(513);
                replace(ref_from_ptr(write, q, stable), incoming)""",
    )
    yield "direct-write", direct, "uint16_t", 513
    effect = change(u16, "read(ref_from_ptr(read, p, stable))", """read({
                    let writer = ref_from_ptr(write, p, stable);
                    let before = replace(writer, u16(6145));
                    assert(before == u16(513));
                    ref_from_ptr(read, p, stable)
                })""")
    effect = change(effect, "assert(direct == observed);", "assert(direct == u16(6145));")
    yield "read-operand-once", effect, "uint16_t", 6145
    store = change(effect, """let before = replace(writer, u16(6145));
                    assert(before == u16(513));""", "store(writer, u16(6145));")
    yield "store", store, "uint16_t", 6145
    yield "signed", scalar(u16, "i16", -32768, -129), "int16_t", -129
    yield "modular", scalar(u16, "m16", 65535, 513), "uint16_t", 513
    yield "usize", scalar(u16, "usize", 4294967297, 8589934593), "size_t", 8589934593
    boolean = (u16.replace("<u16>", "<bool>")
               .replace("u16(257)", "false").replace("u16(513)", "true"))
    boolean = change(boolean, "            assert(old == false);\n", "")
    boolean = change(boolean, "assert(observed == true);", "assert(observed);")
    boolean = change(boolean, "assert(direct == observed);", "assert(direct);")
    yield "boolean", boolean, "_Bool", 1
    matching_layout = change(scalar(u16, "i16", -1234, -317),
                             "try_allocate_one<i16>", "try_allocate_one<u16>")
    yield "same-layout-slot", matching_layout, "int16_t", -317


def refusals(u16, mixed):
    byte = converted(u16, "byte", "byte(octet)", "byte(u8(251))")
    for name, operand, diagnostic in (
        ("wrong-byte", "byte(u16(129))", "NUMERIC-CONVERSION-TYPE"),
        ("implicit", "octet", "P3-TYPE-MISMATCH"),
        ("arity", "byte(octet, octet)", "P3-ARITY"),
        ("range", "byte(u8(u16(256)))", "NUMERIC-CONVERSION-RANGE"),
    ):
        yield name, change(byte, "byte(octet)", operand), diagnostic
    yield "slot-extent", change(u16, "into_slot<u16>", "into_slot<u8>"), "P4-SLOT-SIZE"
    wrong = change(u16, "initialize(empty, u16(257)", "initialize(empty, i16(257)")
    yield "wrong-value-type", wrong, "P3-TYPE-MISMATCH"
    unit = next(source for name, source, *_ in conversions(u16) if name == "bound-unit")
    yield "wrong-unit-incoming", change(unit, "let incoming = { unit };",
                                        "let incoming = { u8(0) };"), "P3-TYPE-MISMATCH"
    wrong = change(u16, "ref_from_ptr(write, q, stable)", "ref_from_ptr(read, q, stable)")
    yield "read-mode", wrong, "P3-TYPE-MISMATCH"
    wrong = change(u16, "let direct = loan_read(life)",
                   "let other = lifetime_domain();\n            let direct = loan_read(other)")
    yield "wrong-domain", wrong, "ALLOCATED-DOMAIN-MISMATCH"
    stale_read = "loan_read(life) { |stable| read(ref_from_ptr(read, p, stable)) };"
    yield "stale", change(
        u16, "let full_raw =", f"{stale_read}\n            let full_raw ="
    ), "P3-STALE-POINTER"
    restart = ("let next = loan_read(life) { |stable| "
               "initialize(empty_again, u16(777), stable) };")
    yield "stale-after-reinitialize", change(
        u16, "let full_raw =", f"{restart}\n            {stale_read}\n            let full_raw ="
    ), "P3-STALE-POINTER"
    release = "deallocate(allocation, full_raw);"
    yield "unreleased", change(u16, release, ""), "P5-SCOPE-OBLIGATION"
    yield "released-twice", change(u16, release, f"{release}\n            {release}"), "P3-USE-AFTER-CONSUME"
    yield "wrong-original", change(
        mixed, "deallocate(second, full_raw2)", "deallocate(first, full_raw2)"
    ), "P4-ALLOCATION-MISMATCH"


def observe(directory, host, sanitizer, c_type, expected):
    flags = list(SUPPORT["STRICT"])
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"))
    executable = directory / "observed"
    for optimization in ("-O0", "-O2"):
        SUPPORT["success"](host, *flags, optimization, "-I", directory,
                           f"-DGRANT_TYPE={c_type}", f"-DLAST_VALUE={expected}",
                           HERE / "observe.c", "-o", executable)
        assert not SUPPORT["success"](executable, "0")
        assert not SUPPORT["success"](executable, "1")
    executable.unlink()
    print(f"{directory.name}: exact layout, one matching free with value {expected}, "
          "normal allocation failure with zero frees", flush=True)


def main(compiler, host, sanitizer):
    u16 = (HERE / "u16.nl").read_text()
    mixed = mixed_origins()
    with TemporaryDirectory(prefix="p2373-") as temporary:
        root = Path(temporary)
        for name, source, c_type, expected in (
            ("r4", (HERE / "r4.nl").read_text(), "uint8_t", 2),
            ("u16", u16, "uint16_t", 513),
            *positives(u16),
            ("mixed-origins", mixed, None, None),
            ("effect-unit", (HERE / "effect-unit.nl").read_text(), None, None),
        ):
            case = root / name
            case.mkdir()
            path = root / (name + ".nl")
            path.write_text(source)
            SUPPORT["native"](compiler, host, sanitizer, path, case)
            if c_type:
                observe(case, host, sanitizer, c_type, expected)
        for name, source, diagnostic in refusals(u16, mixed):
            case = root / name
            case.mkdir()
            path = root / (name + ".nl")
            path.write_text(source)
            SUPPORT["reject"](compiler, path, case, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
