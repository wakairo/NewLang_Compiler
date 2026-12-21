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
