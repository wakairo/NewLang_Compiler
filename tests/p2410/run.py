"""Check normal MATCH joins and the actual Return edges alongside them."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
PRESET = """        Preset => {
            let old = replace(writer, u8(51));
            old
        },
"""
TRIM_RETURN = "        Trim => { return u8(39); },\n"
EXTRA_DEVICE = "    let extra = Dial { reading: u8(23), sibling: u8(27) };\n"


def substitute(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def main(compiler, host, sanitizer, owned):
    normal = (HERE / "three-normal.nl").read_text()
    mixed = (HERE / "mixed-return.nl").read_text()
    with TemporaryDirectory(prefix="p2410-") as tmp:
        def case(name, program):
            directory = Path(tmp) / name
            directory.mkdir()
            source = directory / (name + ".nl")
            source.write_text(program)
            return source, directory

        def native(name, program, inspect=True):
            if inspect:
                program = substitute(program, "    observed\n}", "    read(writer);\n    observed\n}")
            source, directory = case(name, program)
            if inspect:
                assert not SUPPORT["success"](owned, source)
            SUPPORT["native"](compiler, host, sanitizer, source, directory)

        for name in ("three-normal", "mixed-return", "nested-if", "four-wide"):
            native(name, (HERE / (name + ".nl")).read_text())

        product = "struct Reading { value: u8, marker: u8 }\n" + substitute(
            normal, "low: bool) -> u8", "low: bool) -> Reading")
        for result in ("old", "u8(12)", "u8(13)"):
            product = substitute(product, f"            {result}\n",
                                 f"            Reading {{ value: {result}, marker: u8(8) }}\n")
        for device, expected in (("preset", 23), ("trim", 12), ("manual", 13)):
            product = substitute(product, f"    assert({device}_value == u8({expected}));",
                                 f"    assert({device}_value@value == u8({expected}));\n"
                                 f"    assert({device}_value@marker == u8(8));")
        native("product-result", product)

        # The receipt belongs to the whole choice. Its first source arm can
        # terminate and its arm order can differ from variant declaration order.
        native("return-first", substitute(mixed, PRESET + TRIM_RETURN, TRIM_RETURN + PRESET))
        changed = substitute(normal, "            let old = replace(writer, u8(63));",
                              "            store(writer, u8(62));\n"
                              "            let old = replace(writer, u8(63));\n"
                              "            assert(old == u8(62));")
        native("store-then-replace", changed)

        # A mixed IF can exit from an otherwise normal MATCH arm.
        nested_exit = substitute(normal, "            let old = replace(writer, u8(63));",
                                  """            if (low) {
                if (read(writer) == u8(23)) { return u8(71); } else { return u8(72); }
            } else { unit };
            let old = replace(writer, u8(63));""")
        nested_exit = substitute(nested_exit, "assert(trim_value == u8(12))",
                                  "assert(trim_value == u8(71))")
        nested_exit = substitute(nested_exit, "assert(trim@reading == u8(63))",
                                  "assert(trim@reading == u8(23))")
        nested_exit = substitute(nested_exit, "    unit\n}", EXTRA_DEVICE + """    let extra_value = loan_write(extra@reading) { |w| tune(w, Mode::Trim, false) };
    assert(extra_value == u8(12));
    assert(extra@reading == u8(63));
    assert(extra@sibling == u8(27));
    let spare = Dial { reading: u8(24), sibling: u8(27) };
    let spare_value = loan_write(spare@reading) { |w| tune(w, Mode::Trim, true) };
    assert(spare_value == u8(72));
    assert(spare@reading == u8(24));
    assert(spare@sibling == u8(27));
    unit
}""")
        native("normal-arm-with-return", nested_exit)

        nested_match = substitute(normal, "    let observed = match mode {",
                                  "    let observed = if (low) {\n        match mode {")
        nested_match = substitute(nested_match, "    };\n    observed", """        }
    } else {
        let old = replace(writer, u8(44));
        u8(60)
    };
    observed""")
        nested_match = substitute(nested_match, "    unit\n}", EXTRA_DEVICE + """    let extra_value = loan_write(extra@reading) { |w| tune(w, Mode::Preset, false) };
    assert(extra_value == u8(60));
    assert(extra@reading == u8(44));
    assert(extra@sibling == u8(27));
    unit
}""")
        native("match-inside-if", nested_match, inspect=False)

        prefix = substitute(mixed, "    let observed = match mode {",
                            "    if (low) { return u8(90); } else { unit };\n"
                            "    let observed = match mode {")
        prefix = prefix.replace(", true) }", ", false) }")
        prefix = substitute(prefix, "    unit\n}", EXTRA_DEVICE + """    let extra_value = loan_write(extra@reading) { |w| tune(w, Mode::Preset, true) };
    assert(extra_value == u8(90));
    assert(extra@reading == u8(23));
    assert(extra@sibling == u8(27));
    unit
}""")
        native("prior-return", prefix, inspect=False)

        unit = normal.replace("-> u8", "-> unit").replace("let observed = match", "match")
        for result in ("old", "u8(12)", "u8(13)"):
            unit = substitute(unit, f"            {result}\n", "            unit\n")
        unit = substitute(unit, "    observed\n}", "    unit\n}")
        unit = "".join(line for line in unit.splitlines(keepends=True) if "_value ==" not in line)
        native("unit-join", unit, inspect=False)

        different = normal.replace("ref<write,u8>", "ref<write,Dial>")
        for value in (51, 63, 75):
            child = "sibling" if value == 63 else "reading"
            different = substitute(different, f"replace(writer, u8({value}))",
                                   f"replace(writer@{child}, u8({value}))")
        for var in ("preset", "trim", "manual"):
            different = substitute(different, f"loan_write({var}@reading)", f"loan_write({var})")
        different = substitute(different, "assert(trim@reading == u8(63))",
                               "assert(trim@reading == u8(23))")
        different = substitute(different, "assert(trim@sibling == u8(27))",
                               "assert(trim@sibling == u8(63))")
        native("different-child", different, inspect=False)
        wrong_mode = substitute(normal, "loan_write(preset@reading)", "loan_read(preset@reading)")
        escape = substitute(normal,
                            "loan_write(preset@reading) { |w| tune(w, Mode::Preset, true) }",
                            "tune(loan_write(preset@reading) { |w| w }, Mode::Preset, true)")
        for name, program, diagnostic in (
            ("read-mode", wrong_mode, "P3-TYPE-MISMATCH"),
            ("scope-escape", escape, "P8-EXIT-DEPENDENCY"),
        ):
            source, directory = case(name, program)
            outputs = directory / "outputs"
            outputs.mkdir()
            SUPPORT["reject"](compiler, source, outputs, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
