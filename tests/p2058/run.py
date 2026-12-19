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


def observed(code, index, field, destination_first=False, direct_fields=(),
             read_order=(0, 1)):
    array = single(rb"^    nl_array_\d+ (nl_local_\d+) = \{$", code)
    destination = single(rb"^    nl_type_\d+ (nl_local_\d+) = \{", code)
    assert (destination.start() < array.start()) == destination_first
    original, dst = array[1].decode(), destination[1].decode()
    read = single(
        rb"^        const (nl_option_\d+) nl_array4_copy = ([^;]+);$", code
    )
    carrier, operand = (part.decode() for part in read.groups())
    assert operand == f"nl_array4_loan[{index}]"
    actual_read = f"""        const {carrier} *const observed_operand = &({operand});
        if (observed_operand != &{original}[{index}] ||
            sizeof({original}) != 4 * sizeof(*observed_operand) ||
            (uintptr_t)&{original}[1] - (uintptr_t)&{original}[0] != sizeof(*observed_operand))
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
        store + f"""                if (nl_array4_writer != &{dst}.f{field})
                    abort();
                printf("write {field} %u %u\\n", (unsigned)nl_array4_old,
                       (unsigned)*nl_array4_writer);
""".encode(),
    )
    code = code.replace(
        display, display + b'        printf("display %u\\n", (unsigned)nl_array4_match);\n'
    )
    direct = rb"^    \(void\)" + dst.encode() + rb"\.f([01]);$"
    assert tuple(map(int, re.findall(direct, code, re.M))) == direct_fields
    for i in direct_fields:
        access = f"{dst}.f{i}"
        code = code.replace(
            f"    (void){access};".encode(),
            f"    const uint8_t observed_f{i} = {access};\n    (void)observed_f{i};".encode(),
        )
    post = list(re.finditer(
        rb"^    const uint8_t (nl_local_\d+|observed_f[01]) = " + dst.encode()
        + rb"\.f([01]);$", code, re.M
    ))
    assert tuple(int(match[2]) for match in post) == read_order
    bindings = {match[2]: match[1] for match in post}
    marker = b"    (void)" + post[-1][1] + b";"
    after = b'\n    printf("post %u %u\\n", (unsigned)' + bindings[b"0"]
    after += b', (unsigned)' + bindings[b"1"] + b');'
    assert code.count(marker) == 1
    return b"#include <stdio.h>\n#include <stdlib.h>\n" + code.replace(marker, marker + after)


def main(compiler, probe, faults, host, sanitizer):
    source = (root / "update.nl").read_text()
    entry_tail = "\n    unit\n}\n"
    none_arm = "            None => { u8(43) },\n"
    some_start = source.index("            Some(incoming) => {\n")
    some_end = source.index("        };\n        display;", some_start)
    some_arm = source[some_start:some_end]
    some = "Option<u8>::Some(u8(43))"
    none = changed(source, some, "Option<u8>::None")
    entry = "fn main() -> unit {\n"
    destination = "    let queue = QueueSetting { mode: u8(17), reserve: u8(109) };\n"

    def move_destination(sample, before):
        return changed(changed(sample, destination, ""), before, destination + before)

    first_item = "    let cells = Array<Option<u8>,4>{"
    destination_first = move_destination(source, first_item)
    destination_first_none = move_destination(none, first_item)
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
    cases = tuple((*case, False) for case in cases) + (
        ("destination-first-some",
         changed(destination_first, "loan_write(queue@mode)", "loan_write(queue@reserve)"),
         2, 1, 109, (17, 43), 1, True),
        ("destination-first-none", destination_first_none, 1, 0, 17, (17, 109), 1, True),
    )
    named_pair = """    let mode_after = queue@mode;
    let reserve_after = queue@reserve;
    mode_after;
    reserve_after;
"""
    direct_pair = "    queue@mode;\n    queue@reserve;\n"
    direct_some = changed(source, named_pair, direct_pair)
    first_direct = changed(source, named_pair,
                           "    queue@mode;\n    let reserve_after = queue@reserve;\n    reserve_after;\n")
    second_direct = changed(source, named_pair,
                            "    let mode_after = queue@mode;\n    queue@reserve;\n    mode_after;\n")
    cases = tuple((*case, ()) for case in cases) + (
        ("direct-post-some", direct_some, 2, 0, 17, (43, 109), 1, False, (0, 1)),
        ("direct-post-none", changed(destination_first_none, named_pair, direct_pair),
         1, 0, 17, (17, 109), 1, True, (0, 1)),
        ("first-direct-post", first_direct, 2, 0, 17, (43, 109), 1, False, (0,)),
        ("second-direct-post", second_direct, 2, 0, 17, (43, 109), 1, False, (1,)),
    )
    cases += tuple(
        ("implicit-entry-" + name, changed(sample, entry_tail, "\n}\n"), *expected)
        for name, sample, *expected in cases
        if name in ("some", "none", "destination-first-some", "destination-first-none",
                    "direct-post-some", "direct-post-none", "first-direct-post", "second-direct-post")
    )
    missing = "[P6-EXHAUSTIVENESS]: every variant requires exactly one arm"
    duplicate = "[P6-EXHAUSTIVENESS]: duplicate variant arm"
    # A use outside the historical projection shape reaches ordinary
    # lookup, where the unresolved legacy callee is rejected.
    rejects = (
        ("missing-none", changed(source, none_arm, ""), missing),
        ("duplicate-none", changed(source, none_arm, none_arm * 2), duplicate),
        ("missing-some", changed(source, some_arm, ""), missing),
        ("duplicate-some", changed(source, some_arm, some_arm * 2), duplicate),
        ("empty-match", changed(source, none_arm + some_arm, ""), missing),
        ("none-with-payload-pattern", changed(source, "None =>", "None(extra) =>"),
         "P3-UNKNOWN-CALLEE"),
        ("escaped-writer", changed(source,
            "                    replace(writer, incoming);\n                    unit\n                };",
            "                    unit\n                };\n                replace(writer, incoming);"),
         "P3-UNKNOWN-CALLEE"),
        ("unrelated-equal-literal", changed(source, "replace(writer, incoming)", "replace(writer, u8(43))"),
         "P3-UNKNOWN-CALLEE"),
        ("array-not-destination", changed(source, "loan_write(queue@mode)", "loan_write(cells@mode)"),
         "P3-UNKNOWN-CALLEE"),
        ("missing-field", changed(source, "loan_write(queue@mode)", "loan_write(queue@missing)"),
         "FIELD-UNKNOWN-FIELD"),
        ("bounds", changed(source, "usize(1)", "usize(4)"), "ARRAY4-INDEX-BOUNDS"),
        ("index-type", changed(source, "usize(1)", "u8(1)"), "ARRAY4-INDEX-TYPE"),
        ("destination-first-bounds", changed(destination_first, "usize(1)", "usize(4)"),
         "ARRAY4-INDEX-BOUNDS"),
        ("destination-first-wrong-root",
         changed(destination_first, "loan_write(queue@mode)", "loan_write(cells@mode)"),
         "P3-UNKNOWN-CALLEE"),
        ("destination-after-loan", move_destination(source, "    let mode_after"),
         "P3-UNKNOWN-CALLEE"),
        ("direct-post-bounds", changed(direct_some, "usize(1)", "usize(4)"),
         "ARRAY4-INDEX-BOUNDS"),
        ("direct-post-duplicate", changed(direct_some, "    queue@reserve;", "    queue@mode;"),
         "P3-UNKNOWN-CALLEE"),
        ("direct-post-wrong-root", changed(direct_some, "    queue@reserve;", "    cells@reserve;"),
         "P3-UNKNOWN-CALLEE"),
        ("mixed-post-wrong-discard", changed(second_direct, "    mode_after;", "    queue;"),
         "P3-UNKNOWN-CALLEE"),
    )
    rejects += (
        ("implicit-entry-bounds",
         changed(changed(source, entry_tail, "\n}\n"), "usize(1)", "usize(4)"),
         "ARRAY4-INDEX-BOUNDS"),
        ("scalar-entry-tail", changed(source, entry_tail, "\n    u8(71)\n}\n"),
         "P3-UNKNOWN-CALLEE"),
        ("abrupt-entry-return", changed(source, entry_tail, "\n    return unit;\n}\n"),
         "P3-UNKNOWN-CALLEE"),
    )
    with TemporaryDirectory(prefix="p2058-array4-update-") as directory:
        temp = Path(directory)
        witness = temp / "definition.nl"
        for sample in (source, destination_first):
            witness.write_text(changed(sample, entry, "fn witness() -> unit {\n"))
            registered = invoke(probe, witness)
            assert registered.returncode == 0 and not (registered.stdout or registered.stderr), registered
        emitted = {}
        for name, sample, variant, field, old, post, index, dst_first, direct in cases:
            path = temp / name
            path.mkdir()
            code = emit(compiler, path, sample, True)
            if name.startswith("implicit-entry-"):
                assert code == emitted[name.removeprefix("implicit-entry-")]
            emitted[name] = code
            proof = invoke(probe, path / "input.nl", *map(str, (variant, field, old, *post)))
            assert proof.returncode == 0 and not proof.stderr, proof
            native(path, host, sanitizer, code, b"")
            trace = "actual operand\n"
            trace += f"Some 43\nwrite {field} {old} 43\n" if variant == 2 else "None\n"
            trace += f"display 43\npost {post[0]} {post[1]}\n"
            native(path, host, sanitizer, observed(code, index, field, dst_first, direct), trace.encode())
            print(name, "owned and native", trace.splitlines())
        for name, sample, reason in rejects:
            path = temp / name
            path.mkdir()
            refused(compiler, path, sample, reason)
        for name in ("some", "none", "destination-first-some", "destination-first-none",
                     "direct-post-some", "direct-post-none", "first-direct-post",
                     "implicit-entry-some", "implicit-entry-none",
                     "implicit-entry-destination-first-some",
                     "implicit-entry-destination-first-none",
                     "implicit-entry-direct-post-some", "implicit-entry-direct-post-none"):
            path = temp / name
            result = invoke(faults, path / "input.nl", path / "fault.c")
            assert result.returncode == 0 and b"preserved/cleanup; recovery=PASS" in result.stdout, result
            assert (path / "fault.c").read_bytes() == (path / "existing.c").read_bytes()
            print(name, result.stdout.decode().strip())


if __name__ == "__main__":
    main(*sys.argv[1:])
