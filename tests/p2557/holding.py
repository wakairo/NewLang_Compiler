"""Check the actual variant, displacement, and terminal responsibilities."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile


INPUTS = Path(__file__).with_name("holding")
TRACE = INPUTS.parent.parent / "p2507" / "trace.c"
SENTINEL = b"named output remains intact\n"


def run(*argv, expected=0, env=None):
    result = subprocess.run(argv, capture_output=True, env=env, timeout=30)
    if result.returncode != expected:
        raise SystemExit(f"{argv}: expected exit {expected}, got {result}")
    return result


def two_allocation_traces(size):
    return (
        f"A1:{size} A2:{size} F1 F2",
        f"N1:{size}",
        f"A1:{size} N2:{size} F1",
    )


def native(compiler, cc, flags, source, output, traces, *, first_failure=0):
    generated = output / f"{source.stem}.c"
    binary = output / source.stem
    run(compiler, "--check", source)
    run(compiler, "--emit-c17-to", generated, source)
    run(cc, *flags, generated, TRACE,
        "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
    for failed, trace in enumerate(traces, start=first_failure):
        env = dict(os.environ, P2507_FAIL=str(failed))
        result = run(binary, env=env)
        if result.stderr or result.stdout.split() != trace.encode().split():
            raise SystemExit(f"{source.name} allocation {failed}: "
                             f"expected {trace}, got {result}")


def reject(compiler, source, code, output):
    generated = output / f"{source.stem}.c"
    generated.write_bytes(SENTINEL)
    for flags in (("--check",), ("--emit-c17-to", generated)):
        result = run(compiler, *flags, source, expected=3)
        if result.stdout or f"[{code}]".encode() not in result.stderr:
            raise SystemExit(f"{source.name} {flags[0]}: expected {code}, got {result}")
    if generated.read_bytes() != SENTINEL:
        raise SystemExit(f"{source.name}: changed a named output on rejection")


def verify_heap_length_choices(compiler, cc, flags, output):
    traces = ("A1:4x1 A2:8x1 F1 F2", "N1:4x1", "A1:4x1 N2:8x1 F1")
    selected = INPUTS / "heap-length-selected.nl"
    conditional = INPUTS / "heap-length-conditioned.nl"
    for source in (selected, conditional):
        native(compiler, cc, flags, source, output, traces)
    choose = "keep(Two { a: a, b: b }, false)"
    guard = "if (ok) { read(element(span, usize(6))) }"
    finished = "            let x = loan_read(data)"
    for original, name, before, after in (
        (selected, "short", choose, choose.replace("false", "true")),
        (conditional, "opposite", guard, guard.replace("(ok)", "(!ok)")),
        (conditional, "unrelated", guard, guard.replace("(ok)", "(true)")),
        (conditional, "overwritten", finished,
         "            loan_write(ok) { |w| store(w, true) };\n" + finished),
        (conditional, "both-true", "data: old, ok: false", "data: old, ok: true"),
    ):
        source = output / f"heap-length-{name}.nl"
        text = original.read_text()
        assert text.count(before) == 1
        source.write_text(text.replace(before, after))
        reject(compiler, source, "SPAN-ELEMENT-BOUNDS", output)


def verify_returned_owner_field_length(compiler, cc, flags, output):
    source = INPUTS / "heap-length-owner-field.nl"
    traces = (
        "A1:13x1 A2:4x1 F2 F1 A3:13x1 A4:4x1 F3 F4",
        "N1:13x1 A2:13x1 A3:4x1 F2 F3",
        "A1:13x1 N2:4x1 F1 A3:13x1 A4:4x1 F3 F4",
        "A1:13x1 A2:4x1 F2 F1 N3:13x1",
        "A1:13x1 A2:4x1 F2 F1 A3:13x1 N4:4x1 F3",
    )
    native(compiler, cc, flags, source, output, traces)
    observed = "let observed = through_copy(flag);"
    index = "element(s, usize(12))"
    text = source.read_text()
    assert text.count(observed) == text.count(index) == 1
    direct = output / "heap-length-direct-owner-field.nl"
    direct.write_text(text.replace(observed, "let observed = flag;"))
    native(compiler, cc, flags, direct, output, traces)
    unrelated = output / "heap-length-unrelated-owner-field.nl"
    unrelated.write_text(text.replace(observed, "let observed = true;"))
    reject(compiler, unrelated, "SPAN-ELEMENT-BOUNDS", output)
    invalid_type = output / "heap-length-invalid-skipped-index.nl"
    invalid_type.write_text(text.replace(observed, "let observed = false;")
                            .replace(index, "element(s, false)"))
    reject(compiler, invalid_type, "SPAN-INDEX-TYPE", output)


def verify_independent_owners(compiler, cc, flags, output):
    original = INPUTS / "independent-owner-inputs.nl"
    traces = ("A1:1 A2:1 F1 F2", "N1:1 A2:1 F2", "A1:1 N2:1 F1")
    native(compiler, cc, flags, original, output, traces)
    text = original.read_text()
    left = "let left = close_letter(first);"
    right = "let right = close_letter(second);"
    assert text.count(left) == text.count(right) == 1
    both = output / "match-both-owner-inputs.nl"
    both.write_text(text.replace(left, """let left = match first {
        Vacant => { u8(0) },
        Sealed(owner) => { close_letter(Cabinet::Sealed(owner)) },
    };""").replace(right, """let right = match second {
        Sealed(owner) => { close_letter(Cabinet::Sealed(owner)) },
        Vacant => { u8(0) },
    };"""))
    native(compiler, cc, flags, both, output, traces)
    early = "if (left > limit) { return u8(0); } else { unit };\n    " + right
    for name, replacement, diagnostic in (
        ("drop-second", "let right = u8(0);", "P5-SCOPE-OBLIGATION"),
        ("double-first", "let right = close_letter(first);",
         "P3-USE-AFTER-CONSUME"),
        ("early-drop-second", early, "P5-SCOPE-OBLIGATION"),
    ):
        source = output / f"independent-owner-{name}.nl"
        source.write_text(text.replace(right, replacement))
        reject(compiler, source, diagnostic, output)
    product = INPUTS / "independent-owner-copy-result.nl"
    native(compiler, cc, flags, product, output, traces)
    product_text = product.read_text()
    assert product_text.count(right) == 1
    leak = output / "independent-owner-copy-result-leak.nl"
    leak.write_text(product_text.replace(right, "let right = u8(0);"))
    reject(compiler, leak, "P5-SCOPE-OBLIGATION", output)


def verify_single_owner_copy_sum(compiler, cc, flags, output):
    original = INPUTS / "single-owner-copy-sum.nl"
    native(compiler, cc, flags, original, output, ("A1:1 F1", "N1:1"))
    source = output / "single-owner-copy-sum-leak.nl"
    close = "let seal = delegated_close(Cabinet::Sealed(claim));"
    text = original.read_text()
    assert text.count(close) == 1
    source.write_text(text.replace(close, "let seal = u8(5);"))
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)


def verify_owner_loop_exits(compiler, cc, flags, output):
    traces = ("A1:1 F1 A2:1 F2 A3:1 F3", "N1:1", "A1:1 F1 N2:1",
              "A1:1 F1 A2:1 F2 N3:1")
    close_owner = "let v = close_letter(Cabinet::Sealed(claim)); "
    for exit_kind in ("break", "return"):
        original = INPUTS / f"owner-loop-exit-{exit_kind}.nl"
        native(compiler, cc, flags, original, output, traces)
        text = original.read_text()
        assert text.count(close_owner) == 1
        leak = output / f"owner-loop-exit-{exit_kind}-leak.nl"
        leak.write_text(text.replace(close_owner, ""))
        reject(compiler, leak, "P5-SCOPE-OBLIGATION", output)


def verify_owner_result_origins(compiler, cc, flags, output):
    single = ("A1:1 F1", "N1:1")
    native(compiler, cc, flags, INPUTS / "owner-rewrap-result.nl", output, single)
    original = INPUTS / "owner-origin-result.nl"
    native(compiler, cc, flags, original, output,
           ("A1:1 A2:1 F2 F1", "N1:1 A2:1 F2", "A1:1 N2:1 F1"))
    text = original.read_text()
    choose = "choose(first, second, true)"
    assert text.count(choose) == 1
    source = output / "owner-origin-result-second.nl"
    source.write_text(text.replace(choose, "choose(first, second, false)")
                      .replace("seal == u8(5)", "seal == u8(6)"))
    native(compiler, cc, flags, source, output,
           ("A1:1 A2:1 F1 F2", "N1:1 A2:1 F2", "A1:1 N2:1 F1"))
    consume = "let unused = close_letter(second);"
    assert text.count(consume) == 1
    source = output / "owner-origin-result-uneven-arms.nl"
    source.write_text(text.replace(consume, "unit;"))
    reject(compiler, source, "P6-AVAILABILITY-JOIN", output)

    # With no branch join, the original owner instead reaches the exit live.
    start = text.index("    if (pick_first)")
    stop = text.index("\n}\n\nfn main()", start)
    after = text[stop:].replace("seal == u8(5)", "seal == u8(6)")
    source = output / "owner-origin-result-straight.nl"
    source.write_text(text[:start] +
                      "    let unused = close_letter(first);\n    second" + after)
    native(compiler, cc, flags, source, output,
           ("A1:1 A2:1 F1 F2", "N1:1 A2:1 F2", "A1:1 N2:1 F1"))
    source = output / "owner-origin-result-live-at-exit.nl"
    source.write_text(text[:start] + "    second" + after)
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)

    finish_first = "    let closed_first = close_letter(first);\n"
    finish_second = "    let closed_second = close_letter(second);\n"
    fresh = "    open_letter(u8(7))"
    after = text[stop:].replace("seal == u8(5)", "seal == u8(7)")
    traces = ("A1:1 A2:1 F1 F2 A3:1 F3", "N1:1 A2:1 F2 A3:1 F3",
              "A1:1 N2:1 F1 A3:1 F3", "A1:1 A2:1 F1 F2 N3:1")
    for name, result in (("producer", fresh),
                         ("producer-bound", "    let made = open_letter(u8(7));\n    made")):
        source = output / f"owner-origin-result-{name}.nl"
        source.write_text(text[:start] + finish_first + finish_second + result + after)
        native(compiler, cc, flags, source, output, traces)
    source = output / "owner-origin-result-producer-live-input.nl"
    source.write_text(text[:start] + finish_first + fresh + after)
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)

    # An arm can also hand on an owner that it makes (section 18.1e).
    declarations = text[:text.index("fn choose(")]
    conditional = output / "owner-origin-result-producer-in-arm.nl"
    conditional.write_text(declarations + """fn choose(original: Cabinet, i: u8) -> Cabinet {
    if (i < u8(3)) { original } else {
        let closed = close_letter(original);
        open_letter(u8(6))
    }
}

fn visit(i: u8) -> u8 {
    close_letter(choose(open_letter(u8(5)), i))
}

fn main() -> unit {
    let kept = visit(u8(1));
    let made = visit(u8(7));
    unit
}
""")
    native(compiler, cc, flags, conditional, output,
           ("A1:1 F1 A2:1 F2 A3:1 F3", "N1:1 A2:1 F2 A3:1 F3", "A1:1 F1 N2:1 A3:1 F3",
            "A1:1 F1 A2:1 F2 N3:1"))

    original = INPUTS / "owner-distinct-return-tags.nl"
    native(compiler, cc, flags, original, output, single)
    source = output / "owner-distinct-return-rejected.nl"
    text = original.read_text()
    assert text.count("match request(u8(5))") == 1
    source.write_text(text.replace("match request(u8(5))", "match request(u8(11))")
                      .replace("assert(why > u8(9))", "assert(why == u8(11))")
                      .replace("assert(seal == u8(5))", "assert(seal == u8(11))"))
    native(compiler, cc, flags, source, output, ("", ""))


def verify_effectful_owner_choice(compiler, cc, flags, output):
    original = (INPUTS / "owner-origin-result.nl").read_text()
    probe = """fn probe() -> bool {
    match try_heap_array<u8>(usize(2)) {
        None => { false },
        Some(scratch) => { release_heap(scratch); true },
    }
}

"""
    original = original.replace("fn choose(", probe + "fn choose(")
    original = original.replace("seal == u8(5) || seal == u8(0)", "seal <= u8(6)")
    tried = ("A1:1 A2:1 A3:2x1 F3 F2 F1",
             "N1:1 A2:1 A3:2x1 F3 F2",
             "A1:1 N2:1 A3:2x1 F3 F1", "A1:1 A2:1 N3:2x1 F1 F2")
    skipped = ("N1:1 A2:1 F2", "A1:1 N2:1 F1")
    for operator, left, traces in (
        ("&&", "true", tried),
        ("&&", "false", ("A1:1 A2:1 F1 F2", *skipped)),
        ("||", "true", ("A1:1 A2:1 F2 F1", *skipped)),
        ("||", "false", tried),
    ):
        name = "and" if operator == "&&" else "or"
        source = output / f"owner-effectful-{name}-{left}.nl"
        source.write_text(original.replace("if (pick_first)",
                                           f"if (pick_first {operator} probe())")
                          .replace("choose(first, second, true)",
                                   f"choose(first, second, {left})"))
        native(compiler, cc, flags, source, output, traces)

    selected = original.replace("if (pick_first)", "if (pick_first && probe())")
    source = output / "owner-effectful-leak.nl"
    source.write_text(selected.replace("let unused = close_letter(second);", "unit;"))
    reject(compiler, source, "P6-AVAILABILITY-JOIN", output)

    # The reached path carries the same real owner as before. Its returned
    # tag can use the other path's empty tag as well, so both checked calls
    # to close_letter contain the complete runtime match.
    source = output / "owner-effectful-widened-c17.nl"
    source.write_text(selected[:selected.index("fn main()")] + """fn main() -> unit {
    let first = open_letter(u8(5));
    let second = open_letter(u8(6));
    match second {
        Vacant => { let n = close_letter(first); assert(n <= u8(5)) },
        Sealed(claim) => {
            let chosen = choose(first, Cabinet::Sealed(claim), true);
            let seal = close_letter(chosen);
            assert(seal <= u8(6))
        },
    }
}
""")
    native(compiler, cc, flags, source, output,
           (tried[0], tried[1], "A1:1 N2:1 F1", tried[3]))

    variants = selected.replace("Vacant, Sealed(Claim)", "Vacant, Denied, Sealed(Claim)")
    variants = variants.replace("Vacant => { u8(0) },",
                                "Vacant => { u8(0) },\n        Denied => { u8(1) },")
    start = variants.index("fn open_letter(")
    stop = variants.index("fn probe()", start)
    second = variants[start:stop].replace("open_letter(", "open_denied(")
    second = second.replace("Cabinet::Vacant", "Cabinet::Denied")
    variants = variants[:stop] + second + variants[stop:]
    variants = variants.replace("let second = open_letter(u8(6));",
                                "let second = open_denied(u8(6));")
    source = output / "owner-effectful-distinct-tags.nl"
    source.write_text(variants)
    native(compiler, cc, flags, source, output, tried)

    source = output / "owner-effectful-vacant.nl"
    source.write_text(variants.replace("assert(seal <= u8(6))",
                                       "assert(seal == u8(0))"))
    native(compiler, cc, flags, source, output, (tried[1],), first_failure=1)

    denied = variants.replace("choose(first, second, true)",
                              "choose(second, first, true)")
    denied = denied.replace("assert(seal <= u8(6))", "assert(seal == u8(1))")
    denied_trace = (tried[2],)
    source = output / "owner-effectful-denied.nl"
    source.write_text(denied)
    native(compiler, cc, flags, source, output, denied_trace, first_failure=2)

    source = output / "owner-effectful-denied-payload.nl"
    source.write_text(denied.replace("Denied, Sealed(Claim)",
                                     "Denied(u8), Sealed(Claim)")
                      .replace("Denied => { u8(1) }", "Denied(code) => { code }")
                      .replace("Cabinet::Denied }", "Cabinet::Denied(u8(1)) }"))
    native(compiler, cc, flags, source, output, denied_trace, first_failure=2)

    source = output / "owner-effectful-distinct-tags-leak.nl"
    source.write_text(variants.replace("let unused = close_letter(second);", "unit;"))
    reject(compiler, source, "P6-AVAILABILITY-JOIN", output)

    export = """fn choose_for_c() -> u8 {
    let first = open_letter(u8(5));
    let second = open_letter(u8(6));
    close_letter(choose(first, second, true))
}
"""
    declarations = selected[:selected.index("fn main()")]
    source = output / "owner-effectful-experimental-export.nl"
    source.write_text(declarations + export)
    refused = run(compiler, "--experimental-c17-u8-export", "choose_for_c",
                  source, expected=4)
    if refused.stdout or b"[V1-BACKEND-UNSUPPORTED]" not in refused.stderr:
        raise SystemExit(f"{source.name}: expected no experimental export, got {refused}")

    source = output / "owner-effectful-c-library.nl"
    source.write_text(declarations + "export(c) " + export)
    library = output / "owner_effectful_c_library"
    run(compiler, "--check", source)
    run(compiler, "--emit-c-library", library, source)
    driver = output / "owner-effectful-driver.c"
    driver.write_text("""#include "owner_effectful_c_library.h"
#include <stdio.h>
int main(void)
{
    printf("R%u", (unsigned)choose_for_c());
    return 0;
}
""")
    binary = output / "owner-effectful-library-native"
    run(cc, *flags, library.with_suffix(".c"), driver, TRACE,
        "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
    for failed, (trace, answer) in enumerate(zip(tried, (b"R5", b"R0", b"R5", b"R6"))):
        result = run(binary, env=dict(os.environ, P2507_FAIL=str(failed)))
        if result.stderr or result.stdout.split() != trace.encode().split() + [answer]:
            raise SystemExit(f"{source.name} allocation {failed}: expected {trace}, got {result}")


def verify_terminal_owner_choice(compiler, cc, flags, output):
    origin = (INPUTS / "owner-origin-result.nl").read_text()
    declarations = origin[:origin.index("fn choose(")]
    export = """export(c) fn pick(i: u8) -> u8 {
    let a = open_letter(u8(5));
    let b = open_letter(u8(6));
    BODY
}
"""
    choice = """if (i < u8(3)) { let x = close_letter(b); a }
    else { let y = close_letter(a); b }"""
    driver = output / "terminal-owner-driver.c"
    driver.write_text("""#include "terminal-owner.h"
#include <stdio.h>
int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    const uint8_t i = argv[1][0] == '1' ? 1 : 7;
    printf("R%u", (unsigned)pick(i));
    return 0;
}
""")
    library = output / "terminal-owner"
    binary = output / "terminal-owner-native"
    emit = ("--emit-c-library", library)
    generated = library.with_suffix(".c")
    header = library.with_suffix(".h")
    for name, body in (("inline", f"close_letter({choice})"),
                       ("bound", f"let selected = {choice}; close_letter(selected)"),
                       ("scalar", f"let selected = {choice}; "
                        "let value = close_letter(selected); assert(value <= u8(6)); value")):
        source = output / f"terminal-owner-{name}.nl"
        source.write_text(declarations + export.replace("BODY", body))
        run(compiler, "--check", source)
        run(compiler, *emit, source)
        run(cc, *flags, generated, driver, TRACE,
            "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
        for i, failed, expected in (
            ("1", 0, "A1:1 A2:1 F2 F1 R5"),
            ("7", 0, "A1:1 A2:1 F1 F2 R6"),
            ("1", 1, "N1:1 A2:1 F2 R0"),
            ("7", 2, "A1:1 N2:1 F1 R0"),
        ):
            result = run(binary, i, env=dict(os.environ, P2507_FAIL=str(failed)))
            if result.stderr or result.stdout.split() != expected.encode().split():
                raise SystemExit(f"{source.name} {i}/{failed}: expected {expected}, got {result}")

    received = f"let selected = {choice}; let value = close_letter(selected); "
    for name, body, code in (
        ("unclosed", f"close_letter({choice.replace('let x = close_letter(b); ', '')})",
         "P6-AVAILABILITY-JOIN"),
        ("reuse", received + "close_letter(selected)", "P3-USE-AFTER-CONSUME"),
        ("duplicate", received + "let selected = u8(0); value", "P5-DUPLICATE-BINDING"),
        ("as-callee", received + "selected(value)", "P3-NOT-CALLABLE"),
    ):
        source = output / f"terminal-owner-{name}.nl"
        function = ("fn selected(value: u8) -> u8 { value }\n"
                    if name == "as-callee" else "")
        source.write_text(declarations + function + export.replace("BODY", body))
        for file in (generated, header):
            file.write_bytes(SENTINEL)
        for entry in (("--check",), emit):
            result = run(compiler, *entry, source, expected=3)
            if result.stdout or f"[{code}]".encode() not in result.stderr:
                raise SystemExit(f"{source.name} {entry[0]}: expected {code}, got {result}")
        if any(file.read_bytes() != SENTINEL for file in (generated, header)):
            raise SystemExit(f"{source.name}: changed a named library output on rejection")

    source = output / "terminal-owner-loop.nl"
    source.write_text(declarations + """fn visit(i: u8) -> u8 {
    loop (j = u8(0)) {
        if (j < u8(3)) {
            let a = open_letter(u8(5));
            let b = open_letter(u8(6));
            let selected = if (j == i) { let x = close_letter(b); a }
                           else { let y = close_letter(a); b };
            let value = close_letter(selected);
            assert(value <= u8(6));
            continue(j + u8(1));
        } else {
            break j;
        }
    }
}
fn main() -> unit {
    let first = visit(u8(1));
    let second = visit(u8(7));
    assert(first == u8(3) && second == u8(3))
}
""")
    remaining = ("A3:1 A4:1 F4 F3 A5:1 A6:1 F5 F6 "
                 "A7:1 A8:1 F7 F8 A9:1 A10:1 F9 F10 A11:1 A12:1 F11 F12")
    native(compiler, cc, flags, source, output,
           ("A1:1 A2:1 F1 F2 " + remaining, "N1:1 A2:1 F2 " + remaining,
            "A1:1 N2:1 F1 " + remaining))


def verify_nested_owner_loop_exits(compiler, cc, flags, output):
    original = INPUTS / "nested-owner-loop-exits.nl"
    text = original.read_text()
    all_live = "A1:1 A2:1 F1 F2 A3:1 A4:1 F3 F4 A5:1 A6:1 F5 F6"
    after_outer_failure = "N1:1 A2:1 A3:1 F2 F3 A4:1 A5:1 F4 F5"
    native(compiler, cc, flags, original, output,
           (all_live, after_outer_failure, "A1:1 N2:1 F1"))
    close = "let seal = close_letter(Cabinet::Sealed(first));"
    exit_arm = close + "\n                            break i;"
    assert text.count(exit_arm) == 1
    for kind, successor, traces in (
        ("continue", "continue(i + u8(1));",
         (all_live, after_outer_failure,
          "A1:1 N2:1 F1 A3:1 A4:1 F3 F4 A5:1 A6:1 F5 F6")),
        ("return", "return i;",
         (all_live, after_outer_failure, "A1:1 N2:1 F1")),
    ):
        source = output / f"nested-owner-{kind}.nl"
        source.write_text(text.replace(exit_arm, f"{close} {successor}"))
        native(compiler, cc, flags, source, output, traces)
    source = output / "nested-owner-break-leak.nl"
    source.write_text(text.replace(exit_arm, "break i;"))
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)


def verify_loop_custody(compiler, cc, flags, exact, output):
    tail = """                    let first_key = empty_or_end(displaced);
                    let second_key = empty_or_end(custody);
                    assert(first_key == u8(17) && second_key == u8(23));"""
    if exact.count(tail) != 1:
        raise SystemExit("missing the two deposits and their holders")
    unchanged = """                    let first_key = empty_or_end(displaced);
                    let transported = loop (holding = custody, again = true) {
                        if (again) {
                            continue(holding, false);
                        } else {
                            break holding;
                        };
                    };
                    let second_key = empty_or_end(transported);
                    assert(first_key == u8(17) && second_key == u8(23));"""
    accepted = exact.replace(tail, unchanged)
    source = output / "holding-through-loop.nl"
    source.write_text(accepted)
    native(compiler, cc, flags, source, output, two_allocation_traces(40))

    source = output / "holding-dropped-in-loop.nl"
    source.write_text(accepted.replace("continue(holding, false);",
                                       "continue(Holding::Empty, false);"))
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)

    swapped = """                    let transported = loop (holding = custody, spare = displaced, again = true) {
                        if (again) {
                            continue(spare, holding, false);
                        } else {
                            let spare_key = empty_or_end(spare);
                            assert(spare_key == u8(23));
                            break holding;
                        };
                    };
                    let transported_key = empty_or_end(transported);
                    assert(transported_key == u8(17));"""
    source = output / "holding-owner-slot-swap.nl"
    source.write_text(exact.replace(tail, swapped))
    native(compiler, cc, flags, source, output,
           ("A1:40 A2:40 F2 F1",) + two_allocation_traces(40)[1:])


def verify_refusal(compiler, cc, flags, output):
    original = INPUTS / "refused-owner.pank"
    native(compiler, cc, flags, original, output, ("A1:1 F1", "N1:1"))
    text = original.read_text()
    declarations, main_body = text.split("fn main() -> unit {", 1)
    setup, matched = main_body.split("            match try_put(claim, true) {", 1)
    closing = "\n        },\n    }\n}\n"
    assert matched.endswith(closing)
    terminal = """fn finish(decision: Stored) -> u8 {
    match decision {
        Done => { u8(5) },
        Refused(back) => { close_letter(Cabinet::Sealed(back)) },
    }
}

"""
    bodies = []
    for name, full in (("accept", "false"), ("decline", "true")):
        bodies.append(f"fn {name}() -> unit {{" + setup
                      + f"            let decision = try_put(claim, {full});\n"
                      + "            let value = finish(decision);\n"
                      + "            assert(value == u8(5))" + closing)
    source = output / "both-decisions.pank"
    source.write_text(declarations + terminal + "\n".join(bodies)
                      + "\nfn main() -> unit { accept(); decline() }\n")
    native(compiler, cc, flags, source, output,
           ("A1:1 F1 A2:1 F2", "N1:1 A2:1 F2", "A1:1 F1 N2:1"))

    source = output / "return-after-close.pank"
    original_arm = "if (full) { Stored::Refused(claim) }"
    assert text.count(original_arm) == 1
    source.write_text(text.replace(original_arm,
        "if (full) { let used = close_letter(Cabinet::Sealed(claim)); Stored::Refused(claim) }"))
    reject(compiler, source, "P3-USE-AFTER-CONSUME", output)


def verify_runtime_refusal(compiler, cc, flags, output):
    native(compiler, cc, flags, INPUTS / "refused-owner-runtime.pank", output,
           ("A1:1 F1 A2:1 F2", "N1:1 A2:1 F2", "A1:1 F1 N2:1"))
    caller = INPUTS / "refused-owner-caller.pank"
    # The first allocation supplies the runtime flag for the next two owners.
    native(compiler, cc, flags, caller, output,
           ("A1:1 F1 A2:2 A3:2 F2 F3", "N1:1 A2:2 A3:2 F3 F2",
            "A1:1 F1 N2:2", "A1:1 F1 A2:2 N3:2 F2"))
    text = caller.read_text()
    collection = "let value_b = collect(response_b);"
    for name, alternative, code in (
        ("duplicate", collection + " let again = collect(response_b);",
         "P3-USE-AFTER-CONSUME"),
        ("dropped", "let value_b = u8(83);", "P5-SCOPE-OBLIGATION"),
    ):
        source = output / f"refusal-{name}.pank"
        source.write_text(text.replace(collection, alternative))
        reject(compiler, source, code, output)

    first = "let incoming_a = Receipt { life: life_a, token: a, address: ptr_a };"
    second = "let incoming_b = Receipt { life: life_b, token: b, address: ptr_b };"
    source = output / "refusal-wrong-backing.pank"
    source.write_text(text.replace(first, first.replace("token: a", "token: b"))
                      .replace(second, second.replace("token: b", "token: a")))
    reject(compiler, source, "P193-CALL-BACKING", output)


def verify_custody_input(compiler, cc, flags, output):
    original = INPUTS / "fallible-owner-input.pank"
    trial = ("A1:1 F1", "N1:1")
    native(compiler, cc, flags, original, output, trial)
    native(compiler, cc, flags, INPUTS / "fallible-owner-input-runtime.pank", output,
           ("A1:1 F1 A2:1 F2", "N1:1 A2:1 F2", "A1:1 F1 N2:1"))
    text = original.read_text()
    source = output / "custody-input-cleared.pank"
    source.write_text(text.replace("try_put(c, true)", "try_put(c, false)").replace(
        "assert(n == u8(5) || n == u8(0))", "assert(n == u8(0))"))
    native(compiler, cc, flags, source, output, trial)
    source = output / "custody-input-dropped.pank"
    source.write_text(text.replace("if (full) { c }", "if (full) { Cabinet::Vacant }"))
    reject(compiler, source, "P6-AVAILABILITY-JOIN", output)


def verify_mixed_custody(compiler, cc, flags, output):
    original = INPUTS / "mixed-owner-return.pank"
    traces = ("A1:1 F1 A2:1 A3:1 F3 F2", "N1:1 A2:1 A3:1 F3 F2",
              "A1:1 F1 N2:1", "A1:1 F1 A2:1 N3:1 F2")
    native(compiler, cc, flags, original, output, traces)
    text = original.read_text()
    source = output / "mixed-owner-return-reversed.pank"
    source.write_text(text.replace("return u8(11);", "u8(11)")
                      .replace("            u8(21)\n", "            return u8(21);\n")
                      .replace("assert(n == u8(21));", "assert(n == u8(11));"))
    native(compiler, cc, flags, source, output, traces)

    source = output / "mixed-owner-return-unclosed.pank"
    cleanup = ("            let actual = close_letter(Cabinet::Sealed(claim));\n"
               "            assert(actual == u8(5));\n")
    source.write_text(text.replace(cleanup, ""))
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)

    source = output / "mixed-owner-nested-return-overflow.pank"
    use = "                let vacant = result == u8(11) && state == u8(41);"
    source.write_text(text.replace("replace(out, u8(73))", "replace(out, u8(255))")
                      .replace("replace(out, u8(41))", "replace(out, u8(0))")
                      .replace("replace(out, u8(71))", "replace(out, u8(0))")
                      .replace(use, "                let successor = state + u8(1);\n" + use))
    reject(compiler, source, "INTEGER-ARITHMETIC-PRECISION", output)


def verify_factory_outcome(compiler, cc, flags, output):
    original = INPUTS / "fallible-owner.pank"
    trial = ("A1:1 F1", "N1:1")
    native(compiler, cc, flags, original, output, trial)
    text = original.read_text()
    declarations, header, body = text.partition("fn main() -> unit {")
    assert header
    source = output / "forward-owner.pank"
    source.write_text(declarations + """fn forward_letter(v: u8) -> Cabinet {
    let result = open_letter(v);
    return result;
}

""" + header + body.replace("open_letter(u8(5))", "forward_letter(u8(5))")
                         .replace("let n = close_letter(c);",
                                  "let moved = c;\n    let n = close_letter(moved);"))
    native(compiler, cc, flags, source, output, trial)

    source = output / "live-outer-owner.pank"
    source.write_text(declarations + header + """
    match try_allocate_one<u8>() {
        None => { unit },
        Some(outer_grant) => {
            let OneBacking { allocation: outer_room, raw: outer_raw } = outer_grant;
            let outer_slot = into_slot<u8>(outer_raw);
            let outer_domain = lifetime_domain();
            let outer_root = loan_read(outer_domain) { |s| initialize(outer_slot, u8(61), s) };
            let cargo = open_letter(u8(5));
            let current = loan_read(outer_domain) { |s| read(ref_from_ptr(read, outer_root, s)) };
            assert(current == u8(61));
            let returned = close_letter(cargo);
            assert(returned == u8(5) || returned == u8(0));
            let retained = loan_read(outer_domain) { |s| read(ref_from_ptr(read, outer_root, s)) };
            assert(retained == u8(61));
            let released = loan_exclusive_read(outer_domain) { |ending| destroy(outer_root, ending) };
            deallocate(outer_room, erase_slot<u8>(released));
            finalize_domain(outer_domain)
        },
    }
}
""")
    native(compiler, cc, flags, source, output,
           ("A1:1 A2:1 F2 F1", "N1:1", "A1:1 N2:1 F1"))

    source = output / "factory-twice.pank"
    source.write_text(text.replace("let n = close_letter(c);",
                                   "let n = close_letter(c);\n    let again = close_letter(c);"))
    reject(compiler, source, "P3-USE-AFTER-CONSUME", output)
    source = output / "factory-dropped.pank"
    source.write_text(declarations + header + "\n    let c = open_letter(u8(5));\n    unit\n}\n")
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)

    native(compiler, cc, flags, INPUTS / "fallible-owner-loop.pank", output,
           ("A1:1 F1 A2:1 F2 A3:1 F3", "N1:1 A2:1 F2 A3:1 F3",
            "A1:1 F1 N2:1 A3:1 F3", "A1:1 F1 A2:1 F2 N3:1"))

    conditional = INPUTS / "fallible-owner-conditional-trial.pank"
    native(compiler, cc, flags, conditional, output, trial)
    source = output / "taken-conditional-trial.pank"
    source.write_text(conditional.read_text().replace("open_letter(u8(5))", "open_letter(u8(0))")
                      .replace("assert(n == u8(5) || n == u8(0))", "assert(n == u8(0))"))
    native(compiler, cc, flags, source, output, ("", ""))

    for filename, argument, trace in (
        ("fallible-owner-return-before-trial.pank", 0, ("", "")),
        ("fallible-owner-return-after-release.pank", 7, trial),
    ):
        original = INPUTS / filename
        native(compiler, cc, flags, original, output, trial)
        source = output / f"taken-{filename}"
        source.write_text(original.read_text().replace(
            "open_letter(u8(5))", f"open_letter(u8({argument}))").replace(
                "assert(n == u8(5) || n == u8(0))", "assert(n == u8(0))"))
        native(compiler, cc, flags, source, output, trace)

    source = output / "unclosed-owner-return.pank"
    text = (INPUTS / "fallible-owner-return-after-release.pank").read_text()
    source.write_text(text.replace("deallocate(room, raw); return Cabinet::Vacant;",
                                   "return Cabinet::Vacant;"))
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)

    terminal = INPUTS / "fallible-owner-terminal-copy.pank"
    native(compiler, cc, flags, terminal, output, trial)
    source = output / "owner-terminal-copy-first.pank"
    source.write_text(terminal.read_text().replace("displaced: Cabinet, none: u8",
                                                  "none: u8, displaced: Cabinet")
                      .replace("close_letter(c, u8(0))", "close_letter(u8(0), c)"))
    native(compiler, cc, flags, source, output, trial)

    error_code = INPUTS / "fallible-owner-error-code.pank"
    native(compiler, cc, flags, error_code, output, trial)
    source = output / "error-code-actual-payload.pank"
    source.write_text(error_code.read_text().replace("Failed(why) => { why }",
        "Failed(why) => { assert(why == u8(9)); why }").replace(
            "            letter@seal", "            assert(letter@seal == u8(5));\n            letter@seal"))
    native(compiler, cc, flags, source, output, trial)

    direct = INPUTS / "fallible-owner-inline.pank"
    native(compiler, cc, flags, direct, output, trial)
    text = direct.read_text()
    declarations, main = text.split("fn main() -> unit {")
    returns = main.replace("let n = match c", "match c").replace(
        "Vacant => { u8(0) }", "Vacant => { return unit; }").replace(
            "            letter@seal",
            "            assert(letter@seal == u8(5));\n            return unit;").replace(
                "    assert(n == u8(5) || n == u8(0))\n", "")
    source = output / "direct-match-returns.pank"
    source.write_text(declarations + "fn main() -> unit {" + returns)
    native(compiler, cc, flags, source, output, trial)
    source = output / "direct-match-beside-owner.pank"
    source.write_text(text.replace("let c = open_letter(u8(5));",
                                   "let first = open_letter(u8(3));\n    "
                                   "let c = open_letter(u8(5));").replace(
        "assert(n == u8(5) || n == u8(0))",
        "assert(n == u8(5) || n == u8(0));\n    "
        "let previous = close_letter(first);\n    "
        "assert(previous == u8(3) || previous == u8(0))"))
    native(compiler, cc, flags, source, output,
           ("A1:1 A2:1 F2 F1", "N1:1 A2:1 F2", "A1:1 N2:1 F1"))
    source = output / "direct-match-dropped-backing.pank"
    source.write_text(text.replace("            deallocate(room, all);", ""))
    reject(compiler, source, "P5-SCOPE-OBLIGATION", output)


def main():
    compiler, cc, sanitizer = sys.argv[1:]
    flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-O2"]
    if sanitizer != "none":
        flags.extend([f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"])

    with tempfile.TemporaryDirectory(prefix="newlang-holding-") as directory:
        output = Path(directory)
        for filename, size in (("exact-native.nl", 40), ("letter_case.pank", 1),
                               ("corresponding.nl", 40)):
            native(compiler, cc, flags, INPUTS / filename, output,
                   two_allocation_traces(size))
        native(compiler, cc, flags, INPUTS / "sealed_carry.pank", output, ("",))
        # The allocator selects both real Permit tags at runtime.
        native(compiler, cc, flags, INPUTS / "permit-returns.pank", output,
               ("A1:1 F1", "N1:1"))
        variants = INPUTS / "owner-variants.pank"
        native(compiler, cc, flags, variants, output,
               ("A1:1 F1 A2:2 F2", "N1:1 A2:2 F2", "A1:1 F1 N2:2"))
        discarded = output / "discard-owner-variant.pank"
        discarded.write_text(variants.read_text().replace(
            "Returned(parcel) => {", "Returned(_) => {"))
        reject(compiler, discarded, "P6-PAYLOAD-DISCARD", output)
        verify_refusal(compiler, cc, flags, output)
        verify_runtime_refusal(compiler, cc, flags, output)
        verify_custody_input(compiler, cc, flags, output)
        verify_mixed_custody(compiler, cc, flags, output)
        verify_factory_outcome(compiler, cc, flags, output)
        native(compiler, cc, flags, INPUTS / "fallible-owner-exchange.pank", output,
               ("A1:1 A2:1 F1 F2", "N1:1 A2:1 F2", "A1:1 N2:1 F1"))
        withdrawal = INPUTS / "withdraw-owner.pank"
        native(compiler, cc, flags, withdrawal, output, two_allocation_traces(1))
        text = withdrawal.read_text()
        replace = "{ replace(slot, Cabinet::Vacant) }"
        assert text.count(replace) == 1
        source = output / "withdraw-return.pank"
        source.write_text(text.replace(replace, "{ return replace(slot, Cabinet::Vacant); }"))
        native(compiler, cc, flags, source, output, two_allocation_traces(1))
        source = output / "withdraw-unforwarded.pank"
        source.write_text(text.replace(replace,
            "{ let old = replace(slot, Cabinet::Vacant); Cabinet::Vacant }"))
        reject(compiler, source, "CUSTODY-REPLACE-DEFINITION", output)
        unentered = INPUTS / "unentered-old-value.nl"
        native(compiler, cc, flags, unentered, output, ("A1:2 F1", "N1:2"))
        text = unentered.read_text()
        source = output / "unentered-old-value-return.nl"
        source.write_text(text.replace("{ replace(s, T::Held(o)) }",
                                       "{ return replace(s, T::Held(o)); }"))
        native(compiler, cc, flags, source, output, ("A1:2 F1", "N1:2"))
        for name, before, after, diagnostic in (
            ("field", "p: q3, a: a3, d: d3", "missing: q3, a: a3, d: d3",
             "P5-AGGREGATE-FIELD"),
            ("duty", "finalize_domain(d3); deallocate(a3, r3)",
             "finalize_domain(d3); unit", "P5-SCOPE-OBLIGATION"),
        ):
            source = output / f"unentered-{name}.nl"
            source.write_text(text.replace(before, after))
            reject(compiler, source, diagnostic, output)

        owner_call = INPUTS / "unentered-owner-call.nl"
        native(compiler, cc, flags, owner_call, output, ("",))
        verify_heap_length_choices(compiler, cc, flags, output)
        verify_returned_owner_field_length(compiler, cc, flags, output)
        verify_independent_owners(compiler, cc, flags, output)
        verify_single_owner_copy_sum(compiler, cc, flags, output)
        verify_owner_result_origins(compiler, cc, flags, output)
        verify_effectful_owner_choice(compiler, cc, flags, output)
        verify_terminal_owner_choice(compiler, cc, flags, output)
        verify_owner_loop_exits(compiler, cc, flags, output)
        verify_nested_owner_loop_exits(compiler, cc, flags, output)
        # The discarded arm still checks the direct call's actual type.
        source = output / "unentered-call-wrong-type.nl"
        source.write_text(owner_call.read_text().replace(
            "close_letter(Cabinet::Sealed(claim))", "close_letter(claim)"))
        reject(compiler, source, "P3-TYPE-MISMATCH", output)

        # A Return edge and different declaration order use the same proof.
        exact = (INPUTS / "exact-native.nl").read_text()
        head, rest = exact.split("    match value {", 1)
        arms, main = rest.split("\n    }\n}\n\nfn main()", 1)
        explicit = head + "    return match value {" + arms + "\n    };\n}\n\nfn main()" + main
        explicit = explicit.replace(
            "original: ptr<Node>, capacity: Allocation, life: LifetimeDomain",
            "life: LifetimeDomain, original: ptr<Node>, capacity: Allocation",
        ).replace("sum Holding { Empty, Held(Owner), }", "sum Holding { Held(Owner), Empty, }")
        source = output / "explicit-return.nl"
        source.write_text(explicit)
        native(compiler, cc, flags, source, output, two_allocation_traces(40))
        verify_loop_custody(compiler, cc, flags, exact, output)

        for filename, code in (
            ("unreleased-definition.nl", "P5-SCOPE-OBLIGATION"),
            ("wildcard-definition.nl", "P6-PAYLOAD-DISCARD"),
            ("permit-live-root.pank", "P3-GOVERNED-ROOTS-LIVE"),
            ("permit-live-loan.pank", "P3-REF-CONFLICT"),
        ):
            reject(compiler, INPUTS / filename, code, output)

        # Exchange just one authority between two live, same-typed owners.
        text = (INPUTS / "corresponding.nl").read_text()
        left = "let owner_a = Owner { original: pointer, capacity: a, life: life };"
        right = "let owner_b = Owner { original: pointer_b, capacity: b, life: life_b };"
        if text.count(left) != 1 or text.count(right) != 1:
            raise SystemExit("missing the two-owner comparison")
        for name, a, b, code in (
            ("other-allocation", "capacity: a", "capacity: b", "P193-CALL-BACKING"),
            ("other-domain", "life: life ", "life: life_b ", "P193-CALL-DOMAIN"),
        ):
            source = output / f"{name}.nl"
            source.write_text(text.replace(left, left.replace(a, b)).replace(
                right, right.replace(b, a)
            ))
            reject(compiler, source, code, output)


if __name__ == "__main__":
    main()
