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
        for name, text, expected, count in cases():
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

        body = (HERE / "entry-one.pank").read_text().split("\n    ", 1)[1].split(
            "\n}\nfn main()", 1)[0] + "\n"
        for expected, entry in (("accept", 1), ("reject", 0)):
            raw = base / f"fragment-{expected}"
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(body.replace("cursor = usize(1)", f"cursor = usize({entry})"))
            output = success(raw, "fragment", fragment, expected, source)
            print(output.decode().rstrip(), flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
