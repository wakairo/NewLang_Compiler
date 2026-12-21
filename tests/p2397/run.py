"""Verify scoped nominal calls and explicit exits after exact grant cleanup."""

from hashlib import sha256
from pathlib import Path
import resource
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
GRANTS = HERE.parent / "p2391"
SUPPORT = runpy.run_path(str(GRANTS / "run.py"))
TOOLS = SUPPORT["SUPPORT"]
change = SUPPORT["CHANGE"]

ALLOCATION_TRACE = b"""first failure: A failed
second failure: A granted
second failure: B failed
second failure: A freed
success: A granted
success: B granted
success: B freed
success: A freed
"""


def two_grant_returns():
    baseline = GRANTS / "before.nl"
    assert sha256(baseline.read_bytes()).hexdigest() == SUPPORT["FROZEN"]["before.nl"]
    program = baseline.read_text()
    cleanup = program[program.index("            let first_empty"):
                      program.index("            outcome\n")]
    indented_cleanup = "".join("        " + line for line in cleanup.splitlines(True))
    mixed = change(program, "None => { StageOutcome::NoChannel },",
                   "None => { return StageOutcome::NoChannel; assert(false); },")
    mixed = change(mixed, "None => { StageOutcome::NoRoute },",
                   "None => {\n" + indented_cleanup +
                   "                    return StageOutcome::NoRoute;\n                },")
    terminal = change(mixed, cleanup + "            outcome\n", "            outcome\n")
    terminal = change(terminal, "                    prepared\n",
                      indented_cleanup + "                    return prepared;\n")
    terminal = change(terminal, "            let outcome = match", "            match")
    terminal = change(terminal, "            };\n\n            outcome\n", "            }\n")
    return mixed, terminal


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2397-") as tmp:
        root = Path(tmp)
        for name in ("nominal", "fixed-child"):
            directory = root / name
            directory.mkdir()
            TOOLS["native"](compiler, host, sanitizer, HERE / (name + ".nl"), directory)

        combined = (HERE / "grant-return.nl").read_text()
        grant = root / "grant-return.nl"
        grant.write_text(change(combined, """\
fn main() -> unit {
    let observed = stage_contrast();
    unit
}
""", """\
fn verify(expected: u8) -> unit {
    let observed = stage_contrast();
    assert(observed == expected);
}
fn main() -> unit {
    verify(u8(0));
    verify(u8(53));
}
"""))
        SUPPORT["observed_native"](compiler, host, sanitizer, root / grant.stem,
                                   grant, HERE / "grant_probe.c", (), b"")

        mixed, terminal = two_grant_returns()
        for name, program in (("two-mixed-returns", mixed), ("two-all-returns", terminal)):
            path = root / (name + ".nl")
            path.write_text(program)
            SUPPORT["observed_native"](compiler, host, sanitizer, root / name, path,
                                       GRANTS / "allocator_probe.c.txt", (), ALLOCATION_TRACE)

        local = (HERE / "nominal.nl").read_text()
        unused_writer = change(local.split("fn main()", 1)[0], "    read(capability)\n",
                               "    let old = replace(capability@dial, u8(45));\n"
                               "    read(capability)\n") + "fn main() -> unit { unit }\n"
        rejected = (
            ("actual-mode", change(local, "loan_write(target) { |w|", "loan_read(target) { |w|"),
             "P3-TYPE-MISMATCH"),
            ("nominal-identity", "struct Other { dial: u8, marker: u8 }\n" +
             change(local, "let target = Meter", "let target = Other"),
             "P3-TYPE-MISMATCH"),
            ("uninvoked-read-formal-write", unused_writer, "P3-TYPE-MISMATCH"),
            ("escaped-loan",
             change(local, "let initial = loan_read(target) { |r| snapshot(r) };",
                    "let escaped = loan_read(target) { |r| r }; let initial = snapshot(escaped);"),
             "P8-EXIT-DEPENDENCY"),
            ("unreleased-return", change(combined, "            deallocate(allocation, full_raw);\n",
                                         ""), "P5-SCOPE-OBLIGATION"),
            ("return-in-loan", change(combined, "                snapshot(current)",
                                      "                return u8(53);"), "P9-RETURN-CONTEXT"),
            ("wrong-release-origin",
             change(terminal, "deallocate(allocation, second_raw);",
                    "deallocate(first_allocation, second_raw);"), "P4-ALLOCATION-MISMATCH"),
        )
        for name, program, diagnostic in rejected:
            path = root / (name + ".nl")
            path.write_text(program)
            directory = root / name
            directory.mkdir()
            TOOLS["reject"](compiler, path, directory, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
