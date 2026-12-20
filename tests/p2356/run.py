"""Observe actual nested allocation outcomes without changing the source."""
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
success = SUPPORT["success"]


def read_cases(bound):
    first_read = "ref_from_ptr(read, q, stable)"
    second_read = "ref_from_ptr(read, q2, stable)"
    bound_first = f"let actual = {first_read};\n                read(actual)"
    bound_second = f"let actual = {second_read};\n                        read(actual)"
    assert bound_first in bound and bound_second in bound
    direct = bound.replace(bound_first, f"read({first_read})")
    direct = direct.replace(bound_second, f"read({second_read})")
    yield "direct", direct, None

    # A second evaluation would replace 59 with 59 and fail the old-value
    # assertion. The following read must observe this update.
    effect = """{
                    let writer = ref_from_ptr(write, q, stable);
                    let prior = replace(writer, Record { code: u8(73), amount: usize(59) });
                    assert(prior@amount == usize(2));
                    ref_from_ptr(read, q, stable)
                }"""
    for name, source in (("bound", bound), ("direct", direct)):
        yield (
            f"{name}-effect",
            source.replace(first_read, effect, 1).replace(
                "assert(observed@amount == usize(2))",
                "assert(observed@amount == usize(59))",
            ),
            None,
        )
        second = bound if name == "bound" else bound.replace(
            bound_second, f"read({second_read})"
        )
        yield (
            f"{name}-wrong-domain",
            second.replace("observed2 = loan_read(life2)", "observed2 = loan_read(life)"),
            "ALLOCATED-DOMAIN-MISMATCH",
        )
        stale = (
            f"let r = {second_read}; read(r)" if name == "bound"
            else f"read({second_read})"
        )
        yield (
            f"{name}-stale",
            bound.replace(
                "let full_raw2",
                f"let expired = loan_read(life2) {{ |stable| {stale} }};\n"
                "                    let full_raw2",
            ),
            "P3-STALE-POINTER",
        )
        yield (
            f"{name}-shadowed-read",
            source.replace(
                ("read(actual)" if name == "bound" else f"read({first_read})"),
                ("let read = u8(0); read(actual)" if name == "bound"
                 else f"let read = u8(0); read({first_read})"),
                1,
            ),
            "P3-NOT-CALLABLE",
        )


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as temp:
        root = Path(temp)

        def case(name):
            path = root / name
            path.mkdir()
            return path

        for name in ("counter", "mixed"):
            SUPPORT["native"](compiler, host, sanitizer, HERE / (name + ".nl"),
                              case(name))
        mixed = (HERE / "mixed.nl").read_text()
        for name, text, diagnostic in read_cases(mixed):
            source = root / (name + ".nl")
            source.write_text(text)
            if diagnostic is None:
                SUPPORT["native"](compiler, host, sanitizer, source, case(name))
            else:
                SUPPORT["reject"](compiler, source, case(name), diagnostic)
        same = mixed.replace("Tiny { amount: u8(31)", "Record { code: u8(13), amount: usize(31)")
        same = same.replace("Tiny { amount: u8(47)", "Record { code: u8(19), amount: usize(47)")
        same = same.replace("<Tiny>", "<Record>").replace("== u8(31)", "== usize(31)")
        same = same.replace("== u8(47)", "== usize(47)")
        source = root / "same.nl"
        source.write_text(same)
        SUPPORT["native"](compiler, host, sanitizer, source, case("same"))
        three = mixed.replace("code: u8, amount: usize",
                              "code: u8, lead: u16, amount: usize")
        three = three.replace("code: u8(73), amount:",
                              "code: u8(73), lead: u16(321), amount:")
        three = three.replace("assert(old@amount",
                              "assert(observed@lead == u16(321)); assert(old@amount")
        source = root / "three.nl"
        source.write_text(three)
        SUPPORT["native"](compiler, host, sanitizer, source, case("three"))
        for name, old, new, diagnostic in (
            ("extent", "into_slot<Tiny>", "into_slot<Record>", "P4-SLOT-SIZE"),
            ("domain", "old2 = loan_read(life2)", "old2 = loan_read(life)",
             "ALLOCATED-DOMAIN-MISMATCH"),
            ("origin", "deallocate(second, full_raw2)", "deallocate(first, full_raw2)",
             "P4-ALLOCATION-MISMATCH"),
            ("type", "Tiny { amount: u8(31) }", "Record { code: u8(9), amount: usize(3) }",
             "P3-TYPE-MISMATCH"),
            ("escape", "read(actual)", "actual", "P8-EXIT-DEPENDENCY"),
            ("stale", "let full_raw2", "loan_read(life2) { |s| let r = ref_from_ptr(read, q2, s); unit }; let full_raw2",
             "P3-STALE-POINTER"),
            ("active", "loan_exclusive_read(life2) { |ending|\n                        destroy(q2, ending)\n                    }",
             "loan_read(life2) { |s| loan_exclusive_read(life2) { |e| destroy(q2, e) } }",
             "P3-REF-CONFLICT"),
            ("duplicate", "deallocate(second, full_raw2);", "deallocate(second, full_raw2); deallocate(second, full_raw2);",
             "P3-USE-AFTER-CONSUME"),
            ("lost", "deallocate(second, full_raw2);", "", "P5-SCOPE-OBLIGATION"),
        ):
            assert old in mixed
            path = root / (name + ".nl")
            path.write_text(mixed.replace(old, new, 1))
            SUPPORT["reject"](compiler, path, case(name), diagnostic)

        flags = list(SUPPORT["STRICT"])
        if sanitizer != "none":
            flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
        for name in ("mixed", "direct", "bound-effect", "direct-effect", "same"):
            for opt in ("-O0", "-O2"):
                exe = root / "observe"
                first_amount = 59 if name.endswith("-effect") else 2
                success(host, *flags, opt, "-I", root / name,
                        "-DSAME=" + str(int(name == "same")),
                        f"-DFIRST_AMOUNT={first_amount}u",
                        HERE / "observe.c", "-o", exe)
                for fail in (1, 2, 0):
                    assert not success(exe, str(fail))
                    print(name, opt, "failure at", fail, "PASS")


if __name__ == "__main__":
    main(*sys.argv[1:])
