"""Compare processing outside and inside loans, and its intended rejections."""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import resource
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
RULES = runpy.run_path(str(HERE / "rewrite.py"))["RULES"]
# Accepted programs that each rule can rewrite without changing `main`.
SOURCES = {
    "inside-loan": (
        "p2356/closed-first.nl", "p2356/counter.nl", "p2356/mixed.nl", "p2356/retained-live.nl",
        "p2373/effect-unit.nl", "p2373/r4.nl", "p2373/u16.nl", "p2383/one_closed_copy.nl",
        "p2383/one_scalar.nl", "p2391/after.nl", "p2391/before.nl", "p2391/fault.nl", "p2391/repeat.nl",
    ),
    "borrowed-arms": (
        "p2320/coexist.nl", "p2320/fixtures/u8-transport.nl", "p2320/fixtures/usize-transport.nl",
        "p2324/first/one-empty.nl", "p2324/first/transport.nl", "p2324/source/case-sensitive.nl",
        "p2324/source/mixed-return.nl", "p2324/source/nested-match.nl",
        "p2324/source/one-empty-comparison.nl", "p2324/source/option-all-return.nl",
        "p2324/source/ordered-actuals.nl", "p2324/source/ordinary-u32-option.nl",
        "p2324/source/sixteen-return.nl", "p2324/source/unit-loose.nl",
        "p2324/source/wide-scalars-named-byte.nl", "p2327/first/nested-product-transport.nl",
        "p2327/value-match-field.nl", "p2331/combined.nl", "p2344/bool.nl", "p2349/scalar-loan-then-match.nl",
        "p2353/multi.nl", "p2397/caller-exit.nl", "p2397/child-match.nl", "p2404/distinct-match.nl",
        "p2404/if-match-return.nl", "p2404/match-if-return.nl", "p2404/two-normal-match.nl",
        "p2410/four-wide.nl", "p2410/mixed-return.nl", "p2410/nested-if.nl", "p2410/three-normal.nl",
        "p2412/option-direct.nl", "p2412/option-helper.nl", "p2412/sum-direct.nl", "p2412/sum-helper.nl",
    ),
    "payload-helpers": (
        "p2324/first/spec-reading-entry.nl", "p2324/source/borrowed.nl", "p2327/borrow-rollback.nl",
        "p2327/first/reading-entry.nl", "p2327/first/reading-observed.nl", "p2327/nested-borrow.nl",
        "p2327/repair/payload-place.nl", "p2327/repair/tag-and-store.nl", "p2327/repair/tag-reobserve.nl",
        "p2349/borrowed-payload.nl", "p2412/borrowed-match-direct.nl", "p2412/borrowed-match-helper.nl",
        "p2412/borrowed-match-modes.nl", "p2412/borrowed-match-nested.nl",
    ),
}
# These expect injected allocation failures, so both sides stop at an assertion.
ABORTING = {"p2391/after.nl", "p2391/before.nl"}

FAILING_MALLOC = """#include <stdlib.h>
static size_t trials, live;
static void *counted_malloc(size_t size)
{
    void *memory = ++trials == FAILED ? NULL : malloc(size);
    live += memory != NULL;
    return memory;
}
static void counted_free(void *memory)
{
    live -= memory != NULL;
    free(memory);
}
static void check_live(void)
{
    if (live || trials < FAILED) _Exit(9);
}
#define malloc counted_malloc
#define free counted_free
"""

SUM = "sum Signal { Idle, Reading(u8), Other }\n"
CALLER = """
fn main() -> unit {
    let reading = Signal::Reading(u8(5));
    let idle = Signal::Idle;
    let first = loan_write(reading) { |held| observe(held) };
    let second = loan_write(idle) { |held| observe(held) };
    assert(first == u8(5));
    assert(second == u8(9));
    unit
}
"""


LOAN_BEFORE = """fn main() -> unit {
    let value = u8(7);
    let seen = loan_read(value) { |held| read(held) };
    match try_allocate_one<u8>() {
        None => { assert(seen == u8(7)); unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            deallocate(allocation, raw);
            assert(seen == u8(7));
            unit
        },
    }
}
"""


def substitute(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def arms(reading, helpers="", access="write"):
    program = SUM + helpers + f"""fn observe(input: ref<{access},Signal>) -> u8 {{
    match input {{
        Idle => {{ return u8(9); }},
        Reading(held) => {{ {reading} }},
        Other => {{ u8(3) }},
    }}
}}
""" + CALLER
    return program.replace("loan_write", "loan_" + access)


def main(compiler, host, sanitizer, owned):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    success, run = SUPPORT["success"], SUPPORT["run"]
    flags = [*SUPPORT["STRICT"], *([] if sanitizer == "none" else [
        f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"])]
    with TemporaryDirectory(prefix="p2394-") as tmp:
        root = Path(tmp)

        def case(name, program):
            directory = root / name
            directory.mkdir()
            source = directory.with_suffix(".nl")
            source.write_text(program)
            return source, directory

        def positive(name, program):
            source, directory = case(name, program)
            SUPPORT["native"](compiler, host, sanitizer, source, directory)
            return directory / "generated.c"

        def negative(name, program, code):
            source, directory = case(name, program)
            SUPPORT["reject"](compiler, source, directory, code)

        allocation = (HERE / "allocation-in-loan.nl").read_text()
        # The control edges and the payload helpers of every retained call body. A repeated call can have none.
        for name, exits, helpers in (("allocation-in-loan", "none", "none"), ("borrowed-exit", "exits", "none"),
                                     ("payload-helper", "exits", "helpers")):
            assert not success(owned, HERE / (name + ".nl"), exits, helpers)
            positive(name, (HERE / (name + ".nl")).read_text())

        # A lexical ref in `main` is a C pointer, also next to an allocation.
        positive("loan-before-allocation", LOAN_BEFORE)

        # Fail each allocation of a trial: the other arm uses the same loan,
        # and every earlier allocation is still released exactly once.
        for failed, before, after in (
            (1, "early == u8(7)", "early == u8(1)"),
            (2, "early == u8(7)", "early == u8(2)"),
            (3, "later == u8(9)", "later == u8(1)"),
            (4, "later == u8(9)", "later == u8(2)"),
        ):
            source, directory = case(f"allocation-failure-{failed}", substitute(allocation, before, after))
            code = success(compiler, source).decode()
            code = f"#define FAILED {failed}\n" + FAILING_MALLOC + substitute(
                code, "int main(void)\n{\n", "int main(void)\n{\n    if (atexit(check_live)) return 8;\n")
            (directory / "observed.c").write_text(code)
            for level in ("-O0", "-O2"):
                success(host, *flags, level, directory / "observed.c", "-o", directory / "native")
                assert not success(directory / "native")
            print(f"allocation-failure-{failed}: loan used, resources released", flush=True)

        def compare(item):
            rule, name = item
            original = HERE.parent / name
            changed, sites = RULES[rule](original.read_text())
            assert sites, item
            source, directory = case(rule + "-" + name.replace("/", "-")[:-3], changed)
            results = []
            for program in (original, source):
                success(compiler, "--check", program)
                (directory / "generated.c").write_bytes(success(compiler, program))
                success(host, *flags, "-O2", directory / "generated.c", "-o", directory / "native")
                results.append(run(directory / "native"))
            left, right = ((r.returncode, r.stdout, r.stderr) for r in results)
            assert left == right, (item, left, right)
            assert (left != (0, b"", b"")) == (name in ABORTING), (item, left)

        items = [(rule, name) for rule, names in SOURCES.items() for name in names]
        with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
            list(pool.map(compare, items))
        print(f"{len(items)} rewritten programs keep the result of their original", flush=True)

        near = "ref_from_ptr(read, inner, live)"
        outer_in_result = "let held = read(ref_from_ptr(read, outer, stable));\n                            let near"
        for name, old, new, code in (
            ("allocation-other-domain", near, "ref_from_ptr(read, inner, stable)", "ALLOCATED-DOMAIN-MISMATCH"),
            ("allocation-other-root", outer_in_result, outer_in_result.replace("stable", "live"),
             "ALLOCATED-DOMAIN-MISMATCH"),
            ("allocation-mode", f"read({near})", "replace(ref_from_ptr(read, inner, live), "
             "Counter { amount: u8(9) })", "P3-WRITE-REF-REQUIRED"),
            ("allocation-ended-root", "                        result\n",
             "                        let gone = loan_exclusive_read(outer_life) { |ending| destroy(outer, ending) };\n"
             "                        result\n", "P3-REF-CONFLICT"),
            ("allocation-unfinished-domain", "                        finalize_domain(life);\n", "",
             "P5-SCOPE-OBLIGATION"),
            ("allocation-unreleased", "                        deallocate(allocation, empty_raw);\n", "",
             "P5-SCOPE-OBLIGATION"),
        ):
            negative(name, substitute(allocation, old, new), code)

        direct = "let copy = read(held); return copy;"
        positive("arm-return", arms(direct))
        for name, program, code in (
            ("arm-return-live-payload", arms("let old = replace(input, Signal::Idle); " + direct),
             "P6-OCCURRENCE-CONFLICT"),
            ("arm-return-type", arms(direct.replace("return copy", "return usize(5)")), "P9-RETURN-TYPE"),
            ("arm-return-leaves-loan", SUM + """fn main() -> unit {
    let value = Signal::Idle;
    loan_read(value) { |input| match input { Idle => { return unit; }, Reading(_) => { unit }, Other => { unit }, } };
    unit
}
""", "P9-RETURN-CONTEXT"),
            ("arm-break-payload", SUM + """fn main() -> unit {
    let value = Signal::Reading(u8(5));
    let other = u8(3);
    let seen = loan_read(value) { |input|
        let kept = loop (index = usize(0)) {
            match input { Idle => { continue(index); }, Reading(held) => { break held; }, Other => { continue(index); }, }
        };
        read(kept)
    };
    unit
}
""", "P14-ITERATION-ESCAPE"),
        ):
            negative(name, program, code)

        writer = "fn change(input: ref<write,u8>) -> u8 { replace(input, u8(5)) }\n"
        both = """fn change(input: ref<write,u8>, whole: ref<write,Signal>) -> u8 {
    let old = replace(whole, Signal::Idle);
    read(input)
}
"""
        positive("payload-write", arms("change(held)", writer))
        for name, program, code in (
            ("payload-mode", arms("change(held)", writer, "read"), "P3-TYPE-MISMATCH"),
            ("payload-type", arms("change(held)", writer.replace("write,u8", "write,usize").replace("u8(5)", "usize(5)")
                                  .replace("-> u8", "-> usize")), "P3-TYPE-MISMATCH"),
            ("payload-ended", arms("let old = replace(input, Signal::Idle); change(held)", writer),
             "P6-OCCURRENCE-CONFLICT"),
            ("payload-with-root", arms("change(held, input)", both), "P6-OCCURRENCE-CONFLICT"),
            ("payload-escape", arms("let kept = change(held); read(kept)",
                                    "fn change(input: ref<write,u8>) -> ref<write,u8> { input }\n"),
             "P8-SIGNATURE-PRECISION"),
        ):
            negative(name, program, code)


if __name__ == "__main__":
    main(*sys.argv[1:])
