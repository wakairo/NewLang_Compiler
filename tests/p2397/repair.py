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

    fused = match.replace("ref<read,Dial>", "ref<read,u8>").replace("ref<write,Dial>", "ref<write,u8>")
    fused = change(fused, "read(source@reading)", "read(source)")
    fused = fused.replace("dest@reading,", "dest,").replace("read(dest@reading)", "read(dest)")
    fused = fused.replace("loan_read(source)", "loan_read(source@reading)")
    fused = fused.replace("loan_write(dest)", "loan_write(dest@reading)")
    exercise(tool, fused, root, "direct-read-write-and-return")

    reject(tool, change(scalar, "loan_write(dest@reading)", "loan_read(dest@reading)"),
           root, "field-read-cannot-write", "P3-TYPE-MISMATCH")
    unrelated = change(scalar, "let result = loan_write(dest@reading)",
                       "let independent = u8(23); let result = loan_write(independent)")
    reject(tool, unrelated, root, "unrelated-scalar-ref", "P8-FIXED-CHILD-ACTUAL")
    escaped = change(scalar, "let result = loan_write(dest@reading) { |w| tune(w, next) };",
                     "let r = loan_read(dest@reading) { |r| r }; let result = tune(r, next);")
    reject(tool, escaped, root, "field-read-scope-escape", "P8-EXIT-DEPENDENCY")


if __name__ == "__main__":
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    lane, *tool = sys.argv[1:]
    with TemporaryDirectory(prefix="p2397-repair-") as tmp:
        {"closed-prefix": closed_prefix, "caller-exit": caller_exit}[lane](tool, Path(tmp))
