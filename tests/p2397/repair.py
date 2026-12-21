"""Check allocation exit edges and fixed-child calls at their ordinary entry points."""

from pathlib import Path
import resource
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
GRANTS = runpy.run_path(str(HERE.parent / "p2391" / "run.py"))
SUPPORT = GRANTS["SUPPORT"]
change = GRANTS["CHANGE"]


def exercise(tool, source, root, name):
    path = root / (name + ".nl")
    path.write_text(source)
    directory = root / name
    directory.mkdir()
    SUPPORT["native"](*tool, path, directory)


def reject(tool, source, root, name, diagnostic):
    path = root / (name + ".nl")
    path.write_text(source)
    directory = root / name
    directory.mkdir()
    SUPPORT["reject"](tool[0], path, directory, diagnostic)


def closed_prefix(tool, root):
    first = (HERE / "closed-prefix.nl").read_text()
    tail = change(first, "return sequence;", "sequence")
    success = change(tail, "saved@datum\n", "return saved@datum;\n")
    terminal = change(first, "saved@datum\n", "return saved@datum;\n")
    terminal = change(terminal, "let payload = match", "match")
    terminal = change(terminal, "            };\n            payload\n", "            }\n")
    for label, program in (("closed-before-tail", tail), ("closed-before-none-return", first),
                           ("closed-before-some-return", success), ("closed-before-both-return", terminal)):
        source = root / (label + ".nl")
        source.write_text(program)
        GRANTS["observed_native"](*tool, root / label, source, HERE / "closed_prefix_probe.c",
                                  (), b"")
    reject(tool, change(success, "                    deallocate(allocation, backing);\n", ""),
           root, "unreleased-later-grant", "P5-SCOPE-OBLIGATION")


def live_prefix(tool, root):
    base = (HERE / "live-prefix.nl").read_text()
    failed = "                    deallocate(first_allocation, first_raw);\n                    return u16(39);"
    passed = "                    deallocate(first_allocation, first_raw);\n                    actual@value"
    first_release = "            deallocate(first_allocation, first_raw);\n"
    success_return = change(passed, "actual@value", "return actual@value;")
    failure_tail = change(failed, "return u16(39);", "u16(39)")
    all_return = change(base, passed, success_return)
    all_return = change(all_return, "let result = match", "match")
    all_return = change(all_return, "            };\n            result\n", "            }\n")
    failure_return_keep = change(base, passed, "                    actual@value")
    failure_return_keep = change(failure_return_keep, "            result\n", first_release + "            result\n")
    success_return_keep = change(failure_return_keep, failed, "                    u16(39)")
    success_return_keep = change(success_return_keep, "                    actual@value", success_return)
    for label, program in (("live-failure-return-success-tail", base),
                           ("live-all-return", all_return),
                           ("live-both-tail", change(base, failed, failure_tail)),
                           ("live-failure-return-success-keeps-original", failure_return_keep),
                           ("live-success-return-failure-keeps-original", success_return_keep)):
        source = root / (label + ".nl")
        source.write_text(program)
        GRANTS["observed_native"](*tool, root / label, source, HERE / "live_prefix_probe.c", (), b"")
    reject(tool, change(base, failed, "                    return u16(39);"),
           root, "live-unreleased-first-grant", "P5-SCOPE-OBLIGATION")
    reject(tool, change(base, "deallocate(allocation, full)", "deallocate(first_allocation, full)"),
           root, "live-second-raw-with-first-allocation", "P4-ALLOCATION-MISMATCH")


def caller_exit(tool, root):
    match = (HERE / "caller-exit.nl").read_text()
    conditional = change(match, "sum Path { Early, Later }\n", "")
    conditional = change(conditional, "which: Path", "which: bool")
    conditional = change(conditional, "let old = match which {\n        Early => {",
                         "let old = if (which) {")
    conditional = change(conditional, "        },\n        Later => { read(dest@reading) },\n    };",
                         "    } else { read(dest@reading) };")
    conditional = conditional.replace("Path::Early", "true").replace("Path::Later", "false")
    exercise(tool, match, root, "match-return")
    exercise(tool, conditional, root, "if-return")
    normal_write = change(match, "    store(dest@reading, incoming@sibling);\n", "")
    normal_write = change(normal_write, "        Later => { read(dest@reading) },",
                          "        Later => {\n"
                          "            let saved = read(dest@reading);\n"
                          "            store(dest@reading, incoming@sibling);\n"
                          "            saved\n        },")
    exercise(tool, normal_write, root, "match-normal-arm-change")
    return_only = change(conditional, "    let old = if (which) {", "    if (which) {")
    return_only = change(return_only, "    } else { read(dest@reading) };\n"
                         "    store(dest@reading, incoming@sibling);\n"
                         "    Dial { reading: old, sibling: incoming@sibling }",
                         "    } else {\n"
                         "        let old = read(dest@reading);\n"
                         "        store(dest@reading, incoming@sibling);\n"
                         "        return Dial { reading: old, sibling: incoming@sibling };\n"
                         "    }")
    exercise(tool, return_only, root, "if-both-return-with-changes")
    sibling = change(match, "store(dest@reading, incoming@sibling)",
                     "store(dest@sibling, incoming@sibling)")
    sibling = change(sibling, "assert(dest@reading == u8(37));\n    assert(dest@sibling == u8(27));",
                     "assert(dest@reading == u8(33));\n    assert(dest@sibling == u8(37));")
    exercise(tool, sibling, root, "different-fields-across-exits")

    scalar = (HERE / "scalar-child.nl").read_text()
    exercise(tool, scalar, root, "direct-write-child")
    projected = change(scalar, "loan_write(dest@reading) { |w| tune(w, next) }",
                       "loan_write(dest) { |w| tune(w@reading, next) }")
    exercise(tool, projected, root, "projected-write-child")
    wide = change(scalar, "struct Dial { reading: u8,", "struct Dial { reading: u16,")
    wide = change(wide, "ref<write,u8>", "ref<write,u16>")
    wide = wide.replace("u8(23)", "u16(523)").replace("u8(33)", "u16(633)")
    exercise(tool, wide, root, "wide-write-child")
    flag = change(scalar, "struct Dial { reading: u8,", "struct Dial { reading: bool,")
    flag = change(flag, "ref<write,u8>", "ref<write,bool>")
    flag = flag.replace("u8(23)", "true").replace("u8(33)", "false")
    flag = change(flag, "assert(result@reading == true);", "assert(result@reading);")
    flag = change(flag, "assert(dest@reading == false);",
                  "if (dest@reading) { assert(false); } else { unit };")
    exercise(tool, flag, root, "bool-write-child")

    fused = match.replace("ref<read,Dial>", "ref<read,u8>").replace("ref<write,Dial>", "ref<write,u8>")
    fused = change(fused, "read(source@reading)", "read(source)")
    fused = fused.replace("dest@reading,", "dest,").replace("read(dest@reading)", "read(dest)")
    fused = fused.replace("loan_read(source)", "loan_read(source@reading)")
    fused = fused.replace("loan_write(dest)", "loan_write(dest@reading)")
    exercise(tool, fused, root, "direct-read-write-and-return")

    reject(tool, change(scalar, "loan_write(dest@reading)", "loan_read(dest@reading)"),
           root, "field-read-cannot-write", "P3-TYPE-MISMATCH")
    scalar_root = change(scalar, "let result = loan_write(dest@reading)",
                         "let independent = u8(23);\n    let result = loan_write(independent)")
    scalar_root = change(scalar_root, "assert(dest@reading == u8(33));",
                         "assert(independent == u8(33));\n    assert(dest@reading == u8(23));")
    exercise(tool, scalar_root, root, "write-current-scalar-root")
    escaped = change(scalar, "let result = loan_write(dest@reading) { |w| tune(w, next) };",
                     "let r = loan_read(dest@reading) { |r| r }; let result = tune(r, next);")
    reject(tool, escaped, root, "field-read-scope-escape", "P8-EXIT-DEPENDENCY")


def scoped_call_exits(tool, root):
    match = (HERE / "child-match.nl").read_text()
    exercise(tool, match, root, "u8-child-match")
    projected = match.replace("loan_read(source@reading)", "loan_read(source)").replace(
        "loan_write(dest@reading)", "loan_write(dest)").replace("relay(r, w,", "relay(r@reading, w@reading,")
    exercise(tool, projected, root, "u8-projected-match")
    lexical = match.replace("loan_write(dest@reading)", "loan_write(cell)")
    lexical = change(lexical, "    let incoming", "    let cell = u8(23);\n    let incoming")
    for value in (33, 37):
        lexical = change(lexical, f"assert(dest@reading == u8({value}));",
                         f"assert(cell == u8({value}));\n    assert(dest@reading == u8(23));")
    exercise(tool, lexical, root, "u8-lexical-root-match")
    wide = match.replace("u8", "u16")
    for value in (13, 15, 23, 27, 33, 37):
        wide = wide.replace(f"u16({value})", f"u16({500 + value})")
    exercise(tool, wide, root, "u16-child-match")

    both_normal = change(match, "return Dial { reading: displaced, sibling: initial };", "displaced")
    both_normal = change(both_normal, "assert(first@sibling == u8(13));",
                         "assert(first@sibling == u8(37));")
    exercise(tool, both_normal, root, "match-with-two-normal-writes")
    joined = (HERE.parent / "p2404" / "two-normal-match.nl").read_text()
    exercise(tool, joined, root, "same-field-match-replace-copy")
    arm_start = joined.index("        Early =>")
    arm_split = joined.index("        Later =>")
    arm_end = joined.index("    };", arm_split)
    reversed_arms = (joined[:arm_start] + joined[arm_split:arm_end]
                     + joined[arm_start:arm_split] + joined[arm_end:])
    exercise(tool, reversed_arms, root, "same-field-match-reversed")
    exercise(tool, joined.replace("u8", "u16"), root, "same-field-match-u16")
    reject(tool, change(joined, "dest: ref<write,u8>", "dest: ref<read,u8>"),
           root, "same-field-match-read-mode", "P3-TYPE-MISMATCH")
    reject(tool, change(joined, "            saved\n", "            usize(saved)\n"),
           root, "match-incompatible-normal-result", "RESULT-MATCH-CONTINUATION")

    both_places = (HERE / "scalar-root-and-field.nl").read_text()
    exercise(tool, both_places, root, "if-with-lexical-root-and-field-changes")

    boolean = (HERE / "bool-child-read.nl").read_text()
    exercise(tool, boolean, root, "bool-child-read")
    projected = boolean.replace("loan_read(active@ready)", "loan_read(active)").replace(
        "loan_read(idle@ready)", "loan_read(idle)").replace("sample(r,", "sample(r@ready,")
    exercise(tool, projected, root, "bool-projected-read")
    forward = change(boolean, "fn main()",
                     "fn forward(source: ref<read,bool>, incoming: Status) -> Status {\n"
                     "    sample(source, incoming)\n}\n\nfn main()")
    forward = change(forward, "sample(r, idle)", "forward(r, idle)")
    exercise(tool, forward, root, "bool-forwarded-read")

    combined = change(match, "sum Path", "struct Flag { ready: bool, tag: u8 }\n"
                      "struct Report { previous: u8, ready: bool }\nsum Path")
    combined = change(combined, "source: ref<read,u8>", "source: ref<read,bool>")
    combined = change(combined, "incoming: Dial) -> Dial", "incoming: Dial) -> Report")
    combined = combined.replace("loan_read(source@reading)", "loan_read(source@ready)")
    combined = change(combined, "let source = Dial { reading: u8(13), sibling: u8(15) };",
                      "let source = Flag { ready: true, tag: u8(15) };")
    combined = change(combined, "Dial { reading: displaced, sibling: initial }",
                      "Report { previous: displaced, ready: initial }")
    combined = change(combined, "Dial { reading: old, sibling: incoming@sibling }",
                      "Report { previous: old, ready: initial }")
    combined = combined.replace("first@reading", "first@previous").replace(
        "second@reading", "second@previous")
    combined = change(combined, "assert(first@sibling == u8(13));", "assert(first@ready);")
    combined = change(combined, "assert(second@sibling == u8(37));",
                      "assert(second@ready);\n    assert(source@tag == u8(15));")
    exercise(tool, combined, root, "bool-read-with-u8-match-change")

    scalar = (HERE / "scalar-return.nl").read_text()
    exercise(tool, scalar, root, "if-scalar-return-one-change")
    both = change(scalar, "        return saved;",
                  "        store(dest@reading, incoming@sibling);\n        return saved;")
    both = change(both, "assert(second == u8(33));\n    assert(dest@reading == u8(33));",
                  "assert(second == u8(33));\n    assert(dest@reading == u8(37));")
    exercise(tool, both, root, "if-scalar-return-two-changes")
    child = both.replace("ref<write,Dial>", "ref<write,u8>").replace(
        "dest@reading,", "dest,").replace("read(dest@reading)", "read(dest)").replace(
        "loan_write(dest)", "loan_write(dest@reading)")
    exercise(tool, child, root, "if-scalar-return-on-fixed-child")
    bool_result = change(scalar, "-> u8", "-> bool")
    bool_result = change(bool_result, "return displaced;", "return displaced == u8(23);")
    bool_result = change(bool_result, "return saved;", "return saved == u8(23);")
    bool_result = change(bool_result, "assert(first == u8(23));", "assert(first);")
    bool_result = change(bool_result, "assert(second == u8(33));",
                         "if (second) { assert(false); } else { unit };")
    exercise(tool, bool_result, root, "if-bool-return-with-field-change")

    nested = change(scalar, """            let displaced = replace(dest@reading, incoming@reading);
            return displaced;""", """        if (initial == u8(13)) {
            return replace(dest@reading, incoming@reading);
        } else {
            return replace(dest@sibling, incoming@sibling);
        }""")
    nested = change(nested, "    unit\n}", """    let other = Dial { reading: u8(42), sibling: u8(45) };
    let third = loan_read(other) { |r|
        loan_write(dest) { |w| relay(r, w, true, incoming) }
    };
    assert(third == u8(27));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(37));
    unit
}""")
    exercise(tool, nested, root, "if-nested-return-with-different-field-changes")

    read_arm = (HERE / "all-return-read-arm.nl").read_text()
    read_arm = change(read_arm, """    first;
    after_first;
    preserved_first;
    second;
    after_second;
    preserved_second;""", """    assert(first == u8(12));
    assert(after_first == u8(79));
    assert(preserved_first == usize(95));
    assert(second == u8(79));
    assert(after_second == u8(79));
    assert(preserved_second == usize(95));
    assert(port@tag == u8(7));""")
    exercise(tool, read_arm, root, "all-return-read-formal")
    bound_read = change(read_arm, "        return read(destination);",
                        "        let current = read(destination);\n"
                        "        let copied = current;\n"
                        "        return copied;")
    exercise(tool, bound_read, root, "all-return-copy-of-read-formal")

    early = (HERE / "all-return-early-sibling.nl").read_text()
    early = change(early, "    first;\n    after_first;\n    preserved_first;\n"
                   "    second;\n    after_second;\n    preserved_second;",
                   "    assert(first == u8(12));\n"
                   "    assert(after_first == u8(79));\n"
                   "    assert(preserved_first == usize(95));\n"
                   "    assert(second == u8(61));\n"
                   "    assert(after_second == u8(79));\n"
                   "    assert(preserved_second == usize(95));\n"
                   "    assert(port@tag == u8(7));")
    exercise(tool, early, root, "early-return-before-field-if")
    skipped = change(early, "choose_mode(writer, take_then, false)",
                     "choose_mode(writer, take_then, true)")
    skipped = change(skipped, "assert(first == u8(12));",
                     "assert(first == u8(63));")
    skipped = change(skipped, "assert(after_first == u8(79));",
                     "assert(after_first == u8(12));")
    skipped = change(skipped, "assert(after_second == u8(79));",
                     "assert(after_second == u8(12));")
    exercise(tool, skipped, root, "early-return-taken")

    reject(tool, change(boolean, "    Status { ready: read(source), tag: incoming@tag }",
                        "    store(source, incoming@ready);\n"
                        "    Status { ready: read(source), tag: incoming@tag }"),
           root, "bool-read-formal-cannot-write", "P3-TYPE-MISMATCH")
    reject(tool, change(match, "    let first = loan_read(source@reading) { |r|",
                        "    let first = loan_read(source) { |r|"),
           root, "caller-ref-wrong-target-in-match", "P3-TYPE-MISMATCH")


if __name__ == "__main__":
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    lane, *tool = sys.argv[1:]
    with TemporaryDirectory(prefix="p2397-repair-") as tmp:
        root = Path(tmp)
        if lane == "closed-prefix":
            closed_prefix(tool, root)
            live_prefix(tool, root)
        else:
            assert lane == "caller-exit"
            caller_exit(tool, root)
            scoped_call_exits(tool, root)
