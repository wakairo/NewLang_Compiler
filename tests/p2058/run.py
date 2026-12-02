"""Observe the actual Array Copy, branch, one store, and post-loan Copies."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parent
support = runpy.run_path(str(root.parent / "p2045" / "run.py"))
changed, emit, invoke, native, refused = (
    support[key] for key in ("changed", "emit", "invoke", "native", "refused")
)


def single(pattern, code):
    result = list(re.finditer(pattern, code, re.M))
    assert len(result) == 1, (pattern, len(result))
    return result[0]


def observed(code, index, field):
    read = single(
        rb"^        const (nl_option_\d+) nl_array4_copy = ([^;]+);$", code
    )
    carrier, operand = (part.decode() for part in read.groups())
    assert operand == f"nl_array4_loan[{index}]"
    actual_read = f"""        const {carrier} *const observed_operand = &({operand});
        if (observed_operand != &nl_local_1[{index}] ||
            sizeof(nl_local_1) != 4 * sizeof(*observed_operand) ||
            (uintptr_t)&nl_local_1[1] - (uintptr_t)&nl_local_1[0] != sizeof(*observed_operand))
            abort();
        puts("actual operand");
        const {carrier} nl_array4_copy = *observed_operand;"""
    code = code[:read.start()] + actual_read.encode() + code[read.end():]

    none = b"        if (nl_array4_copy.tag == NL_ARRAY4_NONE) {\n"
    incoming = b"            const uint8_t nl_array4_incoming = nl_array4_copy.payload;\n"
    store = b"                *nl_array4_writer = nl_array4_incoming;\n"
    display = b"        (void)nl_array4_match;\n"
    for marker in (none, incoming, store, display):
        assert code.count(marker) == 1
    code = code.replace(none, none + b'            puts("None");\n')
    code = code.replace(
        incoming, incoming + b'            printf("Some %u\\n", (unsigned)nl_array4_incoming);\n'
    )
    code = code.replace(
        store,
        store + f"""                if (nl_array4_writer != &nl_local_2.f{field})
                    abort();
                printf("write {field} %u %u\\n", (unsigned)nl_array4_old,
                       (unsigned)*nl_array4_writer);
""".encode(),
    )
    code = code.replace(
        display, display + b'        printf("display %u\\n", (unsigned)nl_array4_match);\n'
    )
    post = list(re.finditer(
        rb"^    const uint8_t (nl_local_\d+) = nl_local_2\.f([01]);$", code, re.M
    ))
    assert len(post) == 2 and {match[2] for match in post} == {b"0", b"1"}
    bindings = {match[2]: match[1] for match in post}
    marker = b"    (void)" + post[-1][1] + b";"
    after = b'\n    printf("post %u %u\\n", (unsigned)' + bindings[b"0"]
    after += b', (unsigned)' + bindings[b"1"] + b');'
    assert code.count(marker) == 1
    return b"#include <stdio.h>\n#include <stdlib.h>\n" + code.replace(marker, marker + after)


def main(compiler, probe, faults, host, sanitizer):
    source = (root / "update.nl").read_text()
    none_arm = "            None => { u8(43) },\n"
    some_start = source.index("            Some(incoming) => {\n")
    some_end = source.index("        };\n        display;", some_start)
    some_arm = source[some_start:some_end]
    some = "Option<u8>::Some(u8(43))"
    none = changed(source, some, "Option<u8>::None")
    cases = (
        ("some", source, 2, 0, 17, (43, 109), 1),
        ("none", none, 1, 0, 17, (17, 109), 1),
        ("reversed-arms", changed(source, none_arm + some_arm, some_arm + none_arm),
         2, 0, 17, (43, 109), 1),
        ("other-field", changed(source, "loan_write(queue@mode)", "loan_write(queue@reserve)"),
         2, 1, 109, (17, 43), 1),
        ("some-equal", changed(source, "mode: u8(17)", "mode: u8(43)"),
         2, 0, 43, (43, 109), 1),
        ("none-equal", changed(none, "mode: u8(17)", "mode: u8(43)"),
         1, 0, 43, (43, 109), 1),
        ("other-index", changed(changed(
             source, "Option<u8>::None, Option<u8>::Some(u8(43))",
             "Option<u8>::Some(u8(43)), Option<u8>::None"
         ), "usize(1)", "usize(0)"), 2, 0, 17, (43, 109), 0),
    )
    missing = "[P6-EXHAUSTIVENESS]: every variant requires exactly one arm"
    duplicate = "[P6-EXHAUSTIVENESS]: duplicate variant arm"
    rejects = (
        ("missing-none", changed(source, none_arm, ""), missing),
        ("duplicate-none", changed(source, none_arm, none_arm * 2), duplicate),
        ("missing-some", changed(source, some_arm, ""), missing),
        ("duplicate-some", changed(source, some_arm, some_arm * 2), duplicate),
        ("empty-match", changed(source, none_arm + some_arm, ""), missing),
        ("none-with-payload-pattern", changed(source, "None =>", "None(extra) =>"),
         "ARRAY4-FORM-UNSUPPORTED"),
        ("escaped-writer", changed(source,
            "                    replace(writer, incoming);\n                    unit\n                };",
            "                    unit\n                };\n                replace(writer, incoming);"),
         "ARRAY4-FORM-UNSUPPORTED"),
        ("unrelated-equal-literal", changed(source, "replace(writer, incoming)", "replace(writer, u8(43))"),
         "ARRAY4-FORM-UNSUPPORTED"),
        ("array-not-destination", changed(source, "loan_write(queue@mode)", "loan_write(cells@mode)"),
         "ARRAY4-FORM-UNSUPPORTED"),
        ("missing-field", changed(source, "loan_write(queue@mode)", "loan_write(queue@missing)"),
         "FIELD-UNKNOWN-FIELD"),
        ("bounds", changed(source, "usize(1)", "usize(4)"), "ARRAY4-INDEX-BOUNDS"),
        ("index-type", changed(source, "usize(1)", "u8(1)"), "ARRAY4-INDEX-TYPE"),
    )
    with TemporaryDirectory(prefix="p2058-array4-update-") as directory:
        temp = Path(directory)
        witness = temp / "definition.nl"
        witness.write_text(changed(source, "fn main()", "fn witness()"))
        registered = invoke(probe, witness)
        assert registered.returncode == 0 and not (registered.stdout or registered.stderr), registered
        for name, sample, variant, field, old, post, index in cases:
            path = temp / name
            path.mkdir()
            code = emit(compiler, path, sample, True)
            proof = invoke(probe, path / "input.nl", *map(str, (variant, field, old, *post)))
            assert proof.returncode == 0 and not proof.stderr, proof
            native(path, host, sanitizer, code, b"")
            trace = "actual operand\n"
            trace += f"Some 43\nwrite {field} {old} 43\n" if variant == 2 else "None\n"
            trace += f"display 43\npost {post[0]} {post[1]}\n"
            native(path, host, sanitizer, observed(code, index, field), trace.encode())
            print(name, "owned and native", trace.splitlines())
        for name, sample, reason in rejects:
            path = temp / name
            path.mkdir()
            refused(compiler, path, sample, reason)
        for name in ("some", "none"):
            path = temp / name
            result = invoke(faults, path / "input.nl", path / "fault.c")
            assert result.returncode == 0 and b"preserved/cleanup; recovery=PASS" in result.stdout, result
            assert (path / "fault.c").read_bytes() == (path / "existing.c").read_bytes()
            print(name, result.stdout.decode().strip())


if __name__ == "__main__":
    main(*sys.argv[1:])
