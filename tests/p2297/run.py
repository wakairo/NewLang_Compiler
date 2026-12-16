"""The loop header is justified by its entry and every reachable continuation."""

from contextlib import nullcontext
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2234" / "run.py"))
success = SUPPORT["success"]


def cases():
    original = (HERE / "entry-one.pank").read_text()
    copy = original.replace("let difference = cursor",
                            "let saved = cursor;\n        let difference = saved")
    yield "entry-one", original, 2, 3
    yield "alias-one", copy, 2, 3
    larger = (copy.replace("cursor = usize(1)", "cursor = usize(4)")
              .replace("saved - usize(1)", "saved - usize(4)")
              .replace("cursor < usize(3)", "cursor < usize(7)"))
    yield "other-lower", larger, 3, 4

    edge = ("if (cursor < usize(3)) { continue(cursor + usize(1)); }\n"
            "        else { break difference; }")
    two = copy.replace(edge, """if (cursor < usize(2)) { continue(cursor + usize(1)); }
        else { if (cursor < usize(4)) { continue(cursor + usize(1)); }
               else { break difference; } }""")
    yield "two-continues", two, 3, 4
    yield "one-bad-continue", two.replace(
        "cursor < usize(4)) { continue(cursor + usize(1));",
        "cursor < usize(4)) { continue(usize(0));"), "P14-CONTINUE-RANGE", None
    dead = """if (cursor < usize(1)) { continue(usize(0)); }
        else { if (cursor < usize(3)) { continue(cursor + usize(1)); }
               else { break difference; } }"""
    yield "unreachable-continue", original.replace(edge, dead), 2, 3
    yield "unreachable-constant-continue", original.replace(
        edge, dead.replace("cursor < usize(1)", "usize(2) < usize(1)")), 2, 3
    yield "bound-past-copy-and-block", original.replace(
        "    loop (cursor = usize(1))", """    let base = usize(1);
    loop (cursor = { base })""").replace(
        "continue(cursor + usize(1))", "continue({ let next = cursor + usize(1); next })"), 2, 3
    yield "zero-entry", copy.replace("cursor = usize(1)", "cursor = usize(0)"), (
        "USIZE-SUBTRACTION-PRECISION"), None
    yield "other-value", (copy.replace("let saved = cursor", "let saved = other")
                          .replace("calculate() ->", "calculate(other: usize) ->")
                          .replace("= calculate();", "= calculate(usize(0));")), (
        "USIZE-SUBTRACTION-PRECISION"), None
    yield "shadow-zero", copy.replace("let saved = cursor",
                                     "let saved = { let cursor = usize(0); cursor }"), (
        "USIZE-SUBTRACTION-UNDERFLOW"), None
    early = (original.replace("calculate() ->", "calculate(stop: bool) ->")
             .replace("let difference = cursor",
                      "if (stop) { return usize(9); } else { unit };\n"
                      "        let difference = cursor"))
    yield "return-fast", early.replace("= calculate();", "= calculate(usize(0)==usize(0));"), 9, 0
    yield "return-normal", early.replace("= calculate();", "= calculate(usize(0)==usize(1));"), 2, 3



def slot_cases():
    second = (HERE / "entry-second.pank").read_text()
    first = second.replace("phase = usize(21), needle = usize(2)",
                           "needle = usize(2), phase = usize(21)").replace(
        "phase + usize(7), needle + usize(1)", "needle + usize(1), phase + usize(7)"
    ).replace("usize(57), needle + usize(1)", "needle + usize(1), usize(57)")
    middle = first.replace("loop (needle", "loop (spare = usize(67), needle").replace(
        "continue(needle", "continue(spare, needle"
    ).replace("phase == usize(57)", "phase == usize(57) && spare == usize(67)")
    boolean = middle.replace("spare = usize(67)", "spare = usize(7) == usize(7)").replace(
        "spare == usize(67)", "spare")
    yield "tracked-first", first, 2, 3
    yield "tracked-second", second, 2, 3
    yield "tracked-middle", middle, 2, 3
    yield "bool-auxiliary", boolean, 2, 3
    yield "locally-guarded", second.replace("let read",
        "assert(needle >= usize(2));\n        let read"), 2, 3
    yield "broken-second-slot", second.replace("usize(57), needle + usize(1)",
        "usize(57), usize(1)"), "P14-CONTINUE-RANGE", None
    yield "wrong-slot", second.replace(
        "read - usize(2);", "read - usize(2);\n        let independent = phase - usize(1);"
        "\n        independent;"), "USIZE-SUBTRACTION-PRECISION", None


def entry_controls():
    source = (HERE / "entry-second.pank").read_text()
    original = source.partition("\n    ")[2].partition("\n}\nfn main()")[0]
    local = """loop (needle = usize(1), observer = PAD) {
        if (needle >= usize(1)) {
            let snapped = needle;
            let delta = snapped - usize(1);
            if (needle < usize(3)) { continue(needle + usize(1), ACTUAL); }
            else { break delta; }
        } else { break usize(0); }
    }"""
    for name, initializer, actual, diagnostic, status in (
        ("unit-mixed", "unit", "unit", "USIZE-SUBTRACTION-PRECISION", 3),
        ("u16-mixed", "u16(0)", "observer", "USIZE-SUBTRACTION-PRECISION", 3),
        ("usize-local-guard", "usize(0)", "observer", "V1-BACKEND-UNSUPPORTED", 0),
    ):
        rendered = local.replace("PAD", initializer).replace("ACTUAL", actual)
        yield name, source.replace(original, rendered), diagnostic, status
    check_only = """loop (needle = usize(1), observer = unit) {
        if (needle == usize(1)) { continue(usize(3), unit); }
        else { break needle; }
    }"""
    yield "unit-check-only", source.replace(original, check_only), "V1-BACKEND-UNSUPPORTED", 0

def accept(raw, source, compiler, observer, cc, sanitizer, expected, count):
    assert not success(raw, "check", compiler, "--check", source)
    generated = success(raw, "emit", compiler, source)
    named = raw / "named.c"
    assert not success(raw, "named", compiler, "--emit-c17-to", named, source)
    assert named.read_bytes() == generated
    owned = success(raw, "owned", observer, "--names-only", source)
    changed = SUPPORT["observe_scalar_results"](
        generated.decode(), owned, {"observed": expected})
    changed, sites = re.subn(
        r"\(size_t\)\(\(uintmax_t\)(nl_int_\d+_0) - \(uintmax_t\)(nl_int_\d+_1)\)",
        r"measure_subtraction(\1, \2)", changed)
    assert sites == 1
    functions, _ = SUPPORT["checked_names"](owned)
    changed = SUPPORT["insert_main"](changed, functions["main"], (
        ("exit", f"    if (subtractions != {count}) abort();"),))
    observed = """#include <stddef.h>
#include <stdlib.h>
static unsigned subtractions;
static size_t measure_subtraction(size_t left, size_t right)
{
    if (left < right) abort();
    ++subtractions;
    return left - right;
}
""" + changed
    native = SUPPORT["native"]
    native(raw, source, cc, sanitizer, "pristine", generated, b"")
    native(raw, source, cc, sanitizer, "observed", observed.encode(), b"")


def main(compiler, observer, fragment, host, sanitizer, output=None):
    scope = nullcontext(output) if output else TemporaryDirectory(prefix="p2297-")
    with scope as directory:
        base = Path(directory).resolve()
        base.mkdir(parents=True, exist_ok=True)
        for name, text, expected, count in (*cases(), *slot_cases()):
            raw = base / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(text)
            if isinstance(expected, str):
                SUPPORT["check_refusal"](raw, compiler, source, expected.encode())
            else:
                accept(raw, source, compiler, observer, host, sanitizer, expected, count)
            print(f"{name}: {expected} ({count} evaluations)" if count is not None
                  else f"{name}: {expected}, output preserved", flush=True)

        for name, text, diagnostic, check_status in entry_controls():
            raw = base / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(text)
            SUPPORT["check_refusal"](raw, compiler, source, diagnostic.encode(), check_status=check_status)
            print(f"{name}: CHECK {check_status}, {diagnostic}, output preserved", flush=True)

        first = (HERE / "entry-one.pank").read_text()
        second = (HERE / "entry-second.pank").read_text()
        mixed = next(entry_controls())[1]
        fragments = (
            ("one", "accept", first),
            ("second", "accept-second", second),
            ("zero", "reject", first.replace("cursor = usize(1)", "cursor = usize(0)")),
            ("unit", "reject", mixed),
        )
        for name, expected, text in fragments:
            raw = base / f"fragment-{name}"
            raw.mkdir()
            source = raw / "source.pank"
            body = text.partition("\n    ")[2].partition("\n}\nfn main()")[0] + "\n"
            source.write_text(body)
            output = success(raw, "fragment", fragment, expected, source)
            print(output.decode().rstrip(), flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
