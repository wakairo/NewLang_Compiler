"""Run the same ordinary expressions on both sides of an exact grant."""

from hashlib import sha256
from pathlib import Path
import runpy
import resource
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
ONE = runpy.run_path(str(HERE.parent / "p2383" / "run.py"))
SUPPORT = ONE["SUPPORT"]
CHANGE = ONE["change"]
FROZEN = {
    "before.nl": "2cd986cfdccf6ca304c43e08b232d2bde719bd5b220fd82bc822a21224cf1060",
    "after.nl": "dbf64ad3a9a45f89edaaff4465f45ced1f68e7207d68fee6163ce3d1ec855d7a",
    "allocator_probe.c.txt": "898e49d32823fd3b03141e0aabce2140deeba89b07ade859d26818d32f65e78d",
}


def checked_c(compiler, source, directory):
    output = directory / "generated.c"
    assert not SUPPORT["success"](compiler, "--contracts=check", "--check", source)
    code = SUPPORT["success"](compiler, "--contracts=check", source)
    assert code
    output.write_bytes(SUPPORT["PRIOR"])
    assert not SUPPORT["success"](compiler, "--contracts=check", "--emit-c17-to", output, source)
    assert output.read_bytes() == code
    return output


def observed_native(compiler, host, sanitizer, directory, source, probe, defines,
                    expected):
    directory.mkdir()
    c_source = checked_c(compiler, source, directory)
    flags = list(SUPPORT["STRICT"])
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"))
    executable = directory / "native"
    for optimization in ("-O0", "-O2"):
        SUPPORT["success"](host, *flags, optimization, *defines, "-x", "c", c_source,
                           probe, "-Wl,--wrap=main", "-Wl,--wrap=malloc",
                           "-Wl,--wrap=aligned_alloc", "-Wl,--wrap=free",
                           "-o", executable)
        assert SUPPORT["success"](executable) == expected
    executable.unlink()
    print(f"{source.stem}: strict O0/O2, observed allocation and release", flush=True)


def verify_val(compiler, host, sanitizer, root, name, source, expected):
    for fails in (False, True):
        ONE["observe"](compiler, host, sanitizer, root, source,
                       f"{name}-{'failure' if fails else 'success'}",
                       0 if fails else expected, "uint8_t", 41, fails)


def scoped_ref_and_if_cases(scalar):
    for name, read in (
        ("read-block", "read({ current })"),
        ("read-block-projection", "read({ ref_from_ptr(read, p, stable) })"),
        ("read-bound-block", "let selected = { current }; read(selected)"),
        ("read-shadowed-block",
         "let selected = { let current = ref_from_ptr(read, p, stable); "
         "{ current } }; read(selected)"),
    ):
        yield name, CHANGE(scalar, "read(current)", read)

    helper, entry = scalar.split("\n\nfn main()", 1)
    trial_start = helper.index("    match ")
    trial = helper[trial_start:helper.rindex("\n}")]
    nested_trial = "\n" + "\n".join("    " + line for line in trial.splitlines()) + "\n    "
    for arm in ("true", "false"):
        for mode, expression in (("call", " stage_contrast() "),
                                 ("trial", nested_trial)):
            yes, no = (expression, " u8(9) ") if arm == "true" else (" u8(9) ", expression)
            selected = f"if ({arm}) {{{yes}}} else {{{no}}}"
            if mode == "call":
                source = CHANGE(scalar, "let observed = stage_contrast();",
                                f"let observed = {selected};")
            else:
                source = helper[:trial_start] + f"    {selected}\n}}\n\nfn main()" + entry
            yield f"if-{mode}-{arm}", source


def same_nominal_scoped_refs(before):
    source = CHANGE(before, "struct RouteDraft { route: u8, qos: u8 }\n", "")
    source = source.replace("RouteDraft", "ChannelDraft")
    source = CHANGE(source, "{ channel: u8 }", "{ channel: u8, qos: u8 }")
    source = CHANGE(source, "channel: request@channel }, stable",
                    "channel: request@channel, qos: u8(7) }, stable")
    source = CHANGE(source, "route: request@route", "channel: request@route")
    source = CHANGE(source, "route: rt@route", "route: rt@channel")
    source = CHANGE(source, "ref_from_ptr(read, first_ptr, stable);\n"
                    "                        read(current)",
                    "ref_from_ptr(read, first_ptr, stable);\n"
                    "                        read({ current })")
    return CHANGE(source, "ref_from_ptr(read, second_ptr, stable);\n"
                  "                        read(current)",
                  "ref_from_ptr(read, second_ptr, stable);\n"
                  "                        let selected = { current };\n"
                  "                        read(selected)")


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    for name, digest in FROZEN.items():
        assert sha256((HERE / name).read_bytes()).hexdigest() == digest, name
    with TemporaryDirectory(prefix="p2391-") as tmp:
        root = Path(tmp)
        trace = b"""first failure: A failed
second failure: A granted
second failure: B failed
second failure: A freed
success: A granted
success: B granted
success: B freed
success: A freed
"""
        withdrawal = b"""withdrawn: A granted
withdrawn: B granted
withdrawn: B freed
withdrawn: A freed
"""
        probe = HERE / "allocator_probe.c.txt"
        observed_native(compiler, host, sanitizer, root / "v-before", HERE / "before.nl",
                        probe, (), trace)
        observed_native(compiler, host, sanitizer, root / "v-after", HERE / "after.nl",
                        probe, ("-DV2379_CHANGED",), trace + withdrawal)

        scalar = (HERE.parent / "p2383" / "one_scalar.nl").read_text()
        for name, source in scoped_ref_and_if_cases(scalar):
            verify_val(compiler, host, sanitizer, root, name, source, 41)

        before = (HERE / "before.nl").read_text()
        same_nominal = same_nominal_scoped_refs(before)
        same_nominal_path = root / "same-nominal-scoped-refs.nl"
        same_nominal_path.write_text(same_nominal)
        observed_native(compiler, host, sanitizer, root / "same-nominal-scoped-refs",
                        same_nominal_path, probe, (), trace)

        tail = "            actual@value\n"
        helper = scalar[:scalar.index("fn main()")].replace(
            "stage_contrast()", "stage_contrast(input: u8)").replace("value: u8(41)",
                                                                     "value: input")
        for count, failed, wrapper in ((2, 0, False), (2, 1, True),
                                       (2, 2, True), (3, 2, True)):
            body = helper
            if wrapper:
                body += "fn wrapper(x: u8) -> u8 { stage_contrast(x) }\n"
            name = "wrapper" if wrapper else "stage_contrast"
            params = ", ".join(f"r{i}: u8" for i in range(count))
            args = ", ".join(f"{name}(u8({v}))" for v in (27, 41, 61)[:count])
            wants = [0 if failed == i + 1 else value
                     for i, value in enumerate((27, 41, 61)[:count])]
            checks = "".join(f"    assert(r{i} == u8({value}));\n"
                             for i, value in enumerate(wants))
            label = f"calls-{count}-failure-{failed}"
            source = root / (label + ".nl")
            source.write_text(body + f"fn verify({params}) -> unit {{\n{checks}}}\n"
                              f"fn main() -> unit {{ verify({args}); }}\n")
            observed_native(compiler, host, sanitizer, root / label, source,
                            HERE / "repeated_probe.c",
                            (f"-DATTEMPTS={count}", f"-DFAIL_ATTEMPT={failed}"), b"")

        for name, expression, prefix, expected in (
            ("typed-division", "actual@value / u8(2)", "", 20),
            ("wide-division", "u8(u16(actual@value) / u16(2))", "", 20),
            ("checked-conversion", "u8(usize(40) + usize(2))", "", 42),
            ("callee", "half(actual@value)", "fn half(x: u8) -> u8 { x / u8(2) }\n", 20),
            ("match", """match Pick::Present(actual@value) {
                Missing => { u8(0) }, Present(v) => { v },
            }""", "sum Pick { Missing, Present(u8) }\n", 41),
        ):
            source = prefix + CHANGE(scalar, tail, f"            {expression}\n")
            verify_val(compiler, host, sanitizer, root, name, source, expected)

        boolean = scalar.replace("fn stage_contrast() -> u8", "fn stage_contrast() -> bool")
        boolean = CHANGE(boolean, "None => { u8(0) }", "None => { false }")
        boolean = CHANGE(boolean, tail, "            actual@value == u8(41)\n")
        boolean = CHANGE(boolean, "let observed = stage_contrast();",
                         "let observed = if (stage_contrast()) { u8(1) } else { u8(0) };")
        verify_val(compiler, host, sanitizer, root, "bool-result", boolean, 1)

        expired = CHANGE(scalar, "deallocate(allocation, full_raw);", """\
deallocate(allocation, full_raw);
            let expired = p;
            let copied = expired;""")
        verify_val(compiler, host, sanitizer, root, "expired-pointer-copy", expired, 41)

        for name, source, diagnostic in (
            ("wrong-origin", CHANGE(before, "deallocate(allocation, second_raw);",
                                    "deallocate(first_allocation, second_raw);"),
             "P4-ALLOCATION-MISMATCH"),
            ("unreleased", CHANGE(before, "deallocate(allocation, second_raw);", ""),
             "P5-SCOPE-OBLIGATION"),
            ("wrong-nominal", CHANGE(before, "inspect_drafts(ch, rt)",
                                     "inspect_drafts(rt, ch)"), "P3-TYPE-MISMATCH"),
            ("scope-escape", CHANGE(scalar, "read(current)", "current"), "P8-EXIT-DEPENDENCY"),
            ("block-scope-escape", CHANGE(scalar, "read(current)", "{ current }"),
             "P8-EXIT-DEPENDENCY"),
            ("same-type-wrong-domain",
             CHANGE(same_nominal, "ref_from_ptr(read, first_ptr, stable)",
                    "ref_from_ptr(read, second_ptr, stable)"),
             "ALLOCATED-DOMAIN-MISMATCH"),
            ("out-of-range", CHANGE(scalar, tail, "            u8(usize(255) + usize(1))\n"),
             "NUMERIC-CONVERSION-RANGE"),
        ):
            original = root / (name + ".nl")
            original.write_text(source)
            directory = root / name
            directory.mkdir()
            SUPPORT["reject"](compiler, original, directory, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
