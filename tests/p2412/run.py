"""Check scoped helper extraction against the same direct operations."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))


def main(compiler, host, sanitizer, owned):
    with TemporaryDirectory(prefix="p2412-") as tmp:
        def case(name):
            directory = Path(tmp) / name
            directory.mkdir()
            return directory

        def native(name, source):
            SUPPORT["native"](compiler, host, sanitizer, source, case(name))

        for family in ("product", "sum", "option", "array"):
            native(family + "-direct", HERE / (family + "-direct.nl"))
            helper = HERE / (family + "-helper.nl")
            assert not SUPPORT["success"](owned, helper)
            native(family + "-helper", helper)

        helper_match = HERE / "borrowed-match-helper.nl"
        assert not SUPPORT["success"](owned, helper_match, "borrowed-match")
        for name in ("direct", "helper", "modes", "nested"):
            program = "borrowed-match-" + name
            native(program, HERE / (program + ".nl"))
        for name, diagnostic in (
            ("write-read-formal", "P3-TYPE-MISMATCH"),
            ("scope", "SUM-PAYLOAD-SCOPE"),
            ("conflict", "P6-OCCURRENCE-CONFLICT"),
        ):
            program = "borrowed-match-" + name
            SUPPORT["reject"](compiler, HERE / (program + ".nl"), case(program), diagnostic)

        original = (HERE / "sum-helper.nl").read_text()
        array = (HERE / "array-helper.nl").read_text()
        sum_relay = original.replace("fn main() -> unit", """fn relay(input: ref<read,Signal>) -> Signal {
    let copied = input;
    observe(copied)
}

fn main() -> unit""").replace("loan_read(input) { |r| observe(r) }",
                              "loan_write(input) { |r| relay(r) }", 1)
        sum_relay = sum_relay.replace("let independent = Signal::Reading(u8(23));",
                                      "let independent = Signal::Reading(u8(79));")
        sum_relay = sum_relay.replace("    let seen_value = sample(seen);", """    let other_old = loan_write(independent) { |w| revise(w, Signal::Reading(u8(61))) };
    let other_old_value = sample(other_old);
    assert(other_old_value == u8(79));
    let seen_value = sample(seen);""").replace("assert(independent_value == u8(23));",
                                               "assert(independent_value == u8(61));")
        array_relay = array.replace("fn main() -> unit", """fn relay(input: ref<read,Array<u8,3>>) -> u8 { observe(input) }

fn main() -> unit""").replace("loan_read(input) { |r| observe(r) }",
                              "loan_write(input) { |r| relay(r) }", 1)
        array_span = array.replace("    read(element(array_span(input), usize(1)))", """    let full = array_span(input);
    let saved = full;
    read(element(saved, usize(1)))""")
        array_wide = array.replace("u8", "u16").replace("u16(41)", "u16(501)")
        # The former "ineligible" fixture stopped at the old signature precision limit.
        # An unused declaration must still be checked independently.
        unused_domain = ("fn ignore(input: ref<read,LifetimeDomain>) -> unit { unit }\n"
                         "fn main() -> unit { unit }\n")
        domain_call = """fn ignore(input: ref<read,LifetimeDomain>) -> unit { unit }
fn main() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let life = lifetime_domain();
            loan_read(life) { |stable| ignore(stable) };
            finalize_domain(life);
            deallocate(allocation, raw)
        },
    }
}
"""
        for name, program in (("sum-relay", sum_relay), ("array-relay", array_relay),
                              ("array-copied-span", array_span), ("array-wide", array_wide),
                              ("unused-domain-formal", unused_domain),
                              ("domain-loan-call", domain_call)):
            source = Path(tmp) / (name + ".nl")
            source.write_text(program)
            native(name, source)

        live_payload = original.split("fn main()", 1)[0] + """fn main() -> unit {
    let input = Signal::Reading(u8(23));
    loan_write(input) { |w|
        match w {
            Idle => { unit },
            Reading(held) => {
                let previous = revise(w, Signal::Idle);
                read(held);
                unit
            },
        }
    };
    unit
}
"""
        for name, program, diagnostic in (
            ("read-mode", original.replace("loan_write(input) { |w| revise",
                                           "loan_read(input) { |w| revise"),
             "P3-TYPE-MISMATCH"),
            ("wrong-referent", original.replace("let input = Signal::Reading(u8(23));",
                                                "let input = Option<u8>::Some(u8(23));"),
             "P3-TYPE-MISMATCH"),
            ("closed-scope", original.replace("loan_read(input) { |r| observe(r) }",
                                              "observe(loan_read(input) { |r| r })", 1),
             "P8-EXIT-DEPENDENCY"),
            ("invalid-definition", original.split("fn main()", 1)[0].replace(
                "output: ref<write,Signal>", "output: ref<read,Signal>") +
                "fn main() -> unit { unit }\n", "P3-TYPE-MISMATCH"),
            ("array-bounds", array.replace("replace(element(array_span(output), usize(1))",
                                           "replace(element(array_span(output), usize(3))"),
             "SPAN-ELEMENT-BOUNDS"),
            ("live-payload", live_payload, "P6-OCCURRENCE-CONFLICT"),
            ("borrowed-match-closed-actual", helper_match.read_text().replace(
                "loan_read(a) { |r| observe(r) }", "observe(loan_read(a) { |r| r })"),
             "P8-EXIT-DEPENDENCY"),
            ("borrowed-match-read-actual", (HERE / "borrowed-match-modes.nl").read_text().replace(
                "loan_write(first) { |w| revise(w, u8(53)) }",
                "loan_read(first) { |w| revise(w, u8(53)) }"),
             "P3-TYPE-MISMATCH"),
        ):
            source = Path(tmp) / (name + ".nl")
            source.write_text(program)
            SUPPORT["reject"](compiler, source, case(name), diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
