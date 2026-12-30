"""Check consuming sum moves, original Domain custody and allocation traces."""

import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACE = HERE.parent / "p2429" / "trace.c"
SINGLE = {(0, False): "A1 F1", (1, False): "N1"}
ORDERED = {
    (0, False): "A1 A2 F2 F1",
    (1, False): "N1 A2 F2",
    (1, True): "N1 N2",
    (2, False): "A1 N2 F1",
    (2, True): "A1 N2 F1",
}


def native(directory, compiler, host, sanitizer, source, scenarios=SINGLE, *, sizes=False):
    success = SUPPORT["success"]
    assert not success(compiler, "--check", source)
    emitted = success(compiler, source)
    output = directory / f"{source.stem}.c"
    assert not success(compiler, "--emit-c17-to", output, source)
    assert output.read_bytes() == emitted
    flags = []
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"))
    if sizes:
        flags.append("-DP2429_TRACE_SIZES")
    for opt in ("-O0", "-O2"):
        binary = directory / f"{source.stem}{opt}"
        # Preserve the allocator observer even when the host can elide a pair.
        success(host, *SUPPORT["STRICT"], *flags, opt, "-fno-builtin-malloc",
                "-fno-builtin-free", output, TRACE, "-Wl,--wrap=malloc,--wrap=free",
                "-o", binary)
        for (fail, later), expected in scenarios.items():
            env = dict(os.environ, P2429_FAIL=str(fail), P2429_LATER=str(int(later)))
            result = subprocess.run([binary], capture_output=True, text=True,
                                    env=env, timeout=30)
            assert result.returncode == 0 and not result.stderr, result
            assert result.stdout.strip() == expected, (source, opt, fail, later, result)


def mixed_trials(work, compiler, host, sanitizer):
    original = HERE / "mixed_trials.nl"
    text = original.read_text()
    second = "    let second = try_allocate_one<u32>();\n    match second {"
    direct = "    match try_allocate_one<u32>() {"
    first = "    match try_allocate_one<u8>() {"
    bound_first = "    let first = try_allocate_one<u8>();\n    match first {"
    both_bound = text.replace(first, bound_first)
    prefix, matched, suffix = text.partition(second)
    assert matched == second
    helper_body = prefix.replace("fn main()", "fn release_first()").removesuffix(";\n")
    called_first = (helper_body + "\n}\n\nfn main() -> unit {\n    release_first();\n"
                    + second + suffix)
    cases = (
        ("mixed-direct", text.replace(second, direct), 1, 4),
        ("mixed-same-type", text.replace("try_allocate_one<u8>()", "try_allocate_one<u32>()"), 4, 4),
        ("mixed-first-bound", both_bound.replace(second, direct), 1, 4),
        ("mixed-both-bound", both_bound, 1, 4),
        ("mixed-reversed", both_bound.replace(second, second.replace("<u32>", "<u8>"))
         .replace(bound_first, bound_first.replace("<u8>", "<u32>")), 4, 1),
        ("mixed-same-size", both_bound.replace(second, second.replace("<u32>", "<i32>"))
         .replace(bound_first, bound_first.replace("<u8>", "<u32>")), 4, 4),
        ("mixed-first-helper", called_first, 1, 4),
    )

    def observe(source, first_size, second_size):
        outcomes = {
            (0, False): f"A1:{first_size} F1:{first_size} A2:{second_size} F2:{second_size}",
            (1, False): f"N1:{first_size} A2:{second_size} F2:{second_size}",
            (1, True): f"N1:{first_size} N2:{second_size}",
            (2, False): f"A1:{first_size} F1:{first_size} N2:{second_size}",
        }
        native(work, compiler, host, sanitizer, source, outcomes, sizes=True)

    observe(original, 1, 4)
    for name, case, first_size, second_size in cases:
        path = work / f"{name}.nl"
        path.write_text(case)
        observe(path, first_size, second_size)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2468-") as temp:
        work = Path(temp)
        trial = HERE / "trial.nl"
        domain = HERE / "domain.nl"
        ticket = HERE / "ticket.nl"
        borrowed = HERE / "borrowed.nl"
        named_borrowed = HERE / "named_borrowed.nl"
        ordered = HERE / "ordered.nl"
        native(work, compiler, host, sanitizer, trial)
        native(work, compiler, host, sanitizer, domain)
        known_domain = HERE / "known_domain_variant.pank"
        native(work, compiler, host, sanitizer, known_domain, {(0, False): ""})
        known_text = known_domain.read_text()
        spare = work / "known-spare.pank"
        spare.write_text(known_text.replace("Ticket::Held(life)", "Ticket::Spare(life)"))
        native(work, compiler, host, sanitizer, spare, {(0, False): ""})
        native(work, compiler, host, sanitizer, ticket)
        native(work, compiler, host, sanitizer, borrowed)
        native(work, compiler, host, sanitizer, named_borrowed)
        native(work, compiler, host, sanitizer, ordered, ORDERED)
        mixed_trials(work, compiler, host, sanitizer)
        named = named_borrowed.read_text()
        projected = work / "borrowed-field.nl"
        record = "struct Reading { pad: u16, payload: u8, }\n\n" + named
        record = record.replace("try_allocate_one<u8>", "try_allocate_one<Reading>")
        record = record.replace("into_slot<u8>", "into_slot<Reading>")
        record = record.replace("erase_slot<u8>", "erase_slot<Reading>")
        record = record.replace("initialize(slot, u8(83), stable)",
                                "initialize(slot, Reading { pad: u16(1), payload: u8(83) }, stable)")
        projected.write_text(record.replace("read(root)", "read(root@payload)"))
        native(work, compiler, host, sanitizer, projected)
        original = trial.read_text()
        renamed = original.replace("result", "planted").replace("relocated", "transported")
        renamed = renamed.replace("    let planted", "    let marker = u8(47);\n    let planted")
        renamed = renamed.replace("None => { unit }", "None => { assert(marker == u8(47)) }")
        varied = work / "renamed-trial.nl"
        varied.write_text(renamed)
        native(work, compiler, host, sanitizer, varied)
        relay = work / "named-ticket.nl"
        relay.write_text(ticket.read_text().replace("    ticket\n}",
                         "    let original = ticket;\n    return original;\n}"))
        native(work, compiler, host, sanitizer, relay)
        explicit = work / "ordered-return.nl"
        ending = ordered.read_text().replace("    match ready {", "    return match ready {")
        ending = ending.replace("        },\n    }\n}", "        },\n    };\n}", 1)
        explicit.write_text(ending)
        native(work, compiler, host, sanitizer, explicit, ORDERED)

        def reject(name, source, code):
            path = work / f"{name}.nl"
            path.write_text(source)
            directory = work / name
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, code)

        reject("inactive-domain-type", known_text.replace("finalize_domain(other)",
               "finalize_domain(u8(1))"), "P3-TYPE-MISMATCH")
        reject("inactive-domain-drop", known_text.replace("finalize_domain(other)", "unit"),
               "P5-SCOPE-OBLIGATION")
        reject("consumed-trial", original.replace("None => { unit }",
               "None => { let again = relocated; unit }"), "P3-USE-AFTER-CONSUME")
        reject("consume-during-borrow", borrowed.read_text().replace(
               "match loaned", "let premature = moved;\n                match loaned"),
               "P3-REF-CONFLICT")
        wrong_domain = named.replace("let moved = pass_ticket(Ticket::Held(original));",
                                     "let other = lifetime_domain();\n"
                                     "            let moved = pass_ticket(Ticket::Held(other));")
        reject("borrowed-other-domain", wrong_domain, "ALLOCATED-DOMAIN-MISMATCH")
        escaped = named.replace("let before = loan_read(moved)",
                                "let escaped = loan_read(moved)", 1)
        escaped = escaped.replace("let root = ref_from_ptr(read, p, stable);\n"
                                  "                        read(root)", "stable", 1)
        escaped = escaped.replace("assert(before == u8(83))",
                                  "let root = ref_from_ptr(read, p, escaped);\n"
                                  "            let before = read(root);\n"
                                  "            assert(before == u8(83))", 1)
        reject("borrowed-payload-escape", escaped, "SUM-PAYLOAD-SCOPE")
        early = ordered.read_text().replace("fn sequence()", "fn sequence(stop: bool)")
        early = early.replace("    let ready = carried;",
                              "    if (stop) { return unit; } else { unit };\n    let ready = carried;")
        reject("exit-pending", early.replace("sequence() }", "sequence(true) }"),
               "ALLOCATED-LIVE-OUTCOME")
        reject("unconsumed", """fn main() -> unit {
    let pending = try_allocate_one<u8>();
    unit
}
""", "ALLOCATED-OUTCOME-PRECISION")
        mixed = (HERE / "mixed_trials.nl").read_text()
        first, marker, second = mixed.partition("    let second")
        assert marker
        wrong_size = second.replace("deallocate(allocation, raw)",
                                    "let wrong = into_slot<u8>(raw);\n"
                                    "            let raw_again = erase_slot<u8>(wrong);\n"
                                    "            deallocate(allocation, raw_again)")
        reject("mixed-wrong-slot-size", first + marker + wrong_size, "P4-SLOT-SIZE")
        reject("discard-domain", """sum Ticket { Held(LifetimeDomain), }
fn main() -> unit {
    let original = lifetime_domain();
    let ticket = Ticket::Held(original);
    match ticket { Held(_) => { unit }, }
}
""", "P6-PAYLOAD-DISCARD")


if __name__ == "__main__":
    main(*sys.argv[1:])
