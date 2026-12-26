"""Retained loop-entry bounds, reached short-circuit facts and actual arrays."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
READ = "read(element(view, i))"
GUARD = "used < len(view) && cursor < used"
USE = "read(element(view, cursor))"


def change(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def observed_order(compiler, host, source, directory, expected):
    path = directory / "guard.nl"
    path.write_text(source)
    emitted = SUPPORT["success"](compiler, path).decode()
    definition = re.search(r"static uint8_t nl_fn_\d+\([^\n]*\)\n\{", emitted)
    assert definition
    end = emitted.index("\n}\n", definition.start()) + 3
    body = emitted[definition.start():end]
    expressions = re.findall(r"^(\s*const _Bool nl_binary_\d+ = )(.+);$",
                             body, re.MULTILINE)
    assert len(expressions) == 2, expressions
    for index, (prefix, expression) in enumerate(expressions):
        body = body.replace(prefix + expression + ";",
                            prefix + f"nl_observe({index}, {expression});", 1)
    observer = (f"static unsigned nl_trace[{len(expected) + 1}];\n"
                "static size_t nl_trace_count;\n"
                "static _Bool nl_observe(unsigned at, _Bool value) {\n"
                "    if (nl_trace_count >= sizeof(nl_trace) / sizeof(nl_trace[0])) "
                "return 0;\n"
                "    nl_trace[nl_trace_count++] = at;\n"
                "    return value;\n}\n")
    code = emitted[:definition.start()] + observer + body + emitted[end:]
    check = (f"    const unsigned expected[] = {{{','.join(map(str, expected))}}};\n"
             "    if (nl_trace_count != sizeof(expected) / sizeof(expected[0])) "
             "return 17;\n"
             "    for (size_t i = 0; i < nl_trace_count; ++i) "
             "if (nl_trace[i] != expected[i]) return 18;")
    assert code.count("    nl_fn_11();") == 1
    code = code.replace("    nl_fn_11();", "    nl_fn_11();\n" + check, 1)
    out = directory / "observed.c"
    out.write_text(code)
    for level in ("-O0", "-O2"):
        exe = directory / "observed"
        SUPPORT["success"](host, *SUPPORT["STRICT"], level, out, "-o", exe)
        assert not SUPPORT["success"](exe)
        exe.unlink()
    print(f"{directory.name}: short-circuit trace {expected}, strict O0/O2",
          flush=True)


def main(compiler, host, sanitizer):
    read = (HERE / "read.nl").read_text()
    write = (HERE / "write.nl").read_text()
    guard = (HERE / "guard.nl").read_text()
    subtract = (HERE / "subtract.nl").read_text()
    floor = (HERE / "change-floor.nl").read_text()
    store = "store(element(view, i - usize(1)), u8(8));"
    once = change(change(change(floor, "i = usize(3)", "i = usize(2)"),
                         "continue(i)", "continue(i + usize(1))"),
                  "assert(b == u8(2))", "assert(b == u8(8))")
    twice = change(change(once, "i = usize(2)", "i = usize(1)"),
                   "assert(a == u8(1))", "assert(a == u8(8))")
    narrow = (HERE / "narrow.nl").read_text()
    previous = "                    let x = read(element(view, i - usize(1)));"
    current = "                    let current = read(element(view, i));"
    paired = change(subtract, "continue(i + usize(1), x);",
                    "assert(x < current); continue(i + usize(1), x);")
    carried = change(guard, USE, """loop (i = cursor, step = usize(0)) {
            let x = read(element(view, i));
            let keep = i;
            if (step < usize(2)) { continue(keep, step + usize(1)); }
            else { break x; }
        }""")
    limit = change(change(guard, GUARD, "used < len(view)"), USE,
                   """loop (bound = used, step = usize(0)) {
            let x = if (cursor < bound) { read(element(view, cursor)) } else { u8(0) };
            let keep = bound;
            if (step < usize(2)) { continue(keep, step + usize(1)); }
            else { break x; }
        }""")
    split = change(carried, "continue(keep, step + usize(1));",
                   "if (step == usize(0)) { continue(i, usize(1)); } "
                   "else { continue(keep, usize(2)); }")
    with TemporaryDirectory(prefix="p2377-") as temporary:
        root = Path(temporary)

        def case(name, source, run):
            directory = root / name
            directory.mkdir()
            path = directory / (name + ".nl")
            path.write_text(source)
            run(path, directory)

        def native(path, directory):
            SUPPORT["native"](compiler, host, sanitizer, path, directory)

        for name, source in (
            ("change-floor", floor),
            ("change-bound", change(
                floor, store, "let dest = element(view, i - usize(1)); store(dest, u8(8));")),
            ("change-replace", change(
                once, store, "let previous = replace(element(view, i - usize(1)), u8(8)); "
                "assert(previous == u8(2));")),
            ("change-once", once),
            ("change-twice", twice),
            ("actual-read", read),
            ("outer-block-copy", change(
                change(read, "        if (used <= len(view)) {",
                       "        let limit = { let copied = used; copied };\n"
                       "        let extent = len(view);\n"
                       "        if (used <= extent) {"),
                "i < used", "i < limit")),
            ("actual-write", write),
            ("constant-limit-write",
             change(write, "used <= len(view)", "used <= usize(8)")),
            ("only-normal-edge", change(
                change(read, "    loan_read(input)",
                       "    if (used > usize(8)) { return u8(0); } "
                       "else { unit };\n    loan_read(input)"),
                "        if (used <= len(view)) {\n", "" ).replace(
                    "        } else { u8(0) }\n", "")),
            ("guard-extent-first", guard),
            ("guard-index-first", change(guard, GUARD,
                                        "cursor < used && used < len(view)")),
            ("guard-nested", change(
                guard, f"if ({GUARD}) {{ {USE} }} else {{ u8(0) }}",
                f"if (used < len(view)) {{ if (cursor < used) {{ {USE} }} "
                "else { u8(0) } } else { u8(0) }")),
            ("guard-named", change(
                guard, f"if ({GUARD}) {{ {USE} }} else {{ u8(0) }}",
                f"let good = {GUARD}; if (good) {{ {USE} }} else {{ u8(0) }}")),
            ("positive-subtraction", subtract),
            ("direct-first", change(paired, previous, current + "\n" + previous)),
            ("subtract-first", change(paired, previous, previous + "\n" + current)),
            ("stronger-entry", change(paired.replace(previous, previous + "\n" + current),
                                      "i = usize(1)", "i = usize(2)")),
            ("same-copy", carried),
            ("same-limit", limit),
            ("both-edges", split),
            ("other-index-below", change(change(change(
                split, "continue(keep,", "continue(used,"),
                "actual0 == u8(3)", "actual0 == u8(4)"), "actual3 == u8(1)", "actual3 == u8(2)")),
            ("second-slot", change(change(carried, "i = cursor, step = usize(0)",
                                           "step = usize(0), i = cursor"),
                                   "continue(keep, step + usize(1))",
                                   "continue(step + usize(1), keep)")),
            ("same-direct", change(carried, "continue(keep,", "continue(i,")),
            ("same-original", change(carried, "continue(keep,", "continue(cursor,")),
            ("retained-conversion", narrow),
            # The loop variable is 0 or 1 here: it continues only from below 1.
            ("loop-variable-conversion", change(
                change(narrow, "u8(used)", "u8(i)"), "value == u8(231)", "value == u8(1)")),
        ):
            case(name, source, native)

        for name, condition, expected in (
            ("trace-extent-first", GUARD,
             (0, 1, 0, 0, 1, 0, 1, 0, 1)),
            ("trace-index-first", "cursor < used && used < len(view)",
             (0, 1, 0, 1, 0, 0, 1, 0)),
        ):
            directory = root / name
            directory.mkdir()
            observed_order(compiler, host, change(guard, GUARD, condition)
                           if condition != GUARD else guard,
                           directory, expected)

        negatives = (
            ("change-below", change(floor, "i = usize(3)", "i = usize(0)"),
             "USIZE-SUBTRACTION-PRECISION"),
            ("change-past", change(floor, "i < usize(3)", "i <= usize(3)"),
             "SPAN-ELEMENT-BOUNDS"),
            ("one-changed-edge", change(split, "continue(keep,", "continue(usize(8),"),
             "SPAN-ELEMENT-BOUNDS"),
            ("changed-index", change(carried, "continue(keep,", "continue(usize(8),"),
             "SPAN-ELEMENT-BOUNDS"),
            ("missing-bound", change(read, "used <= len(view)",
                                     "used > usize(0)"), "SPAN-ELEMENT-BOUNDS"),
            ("equal-to-length", change(read, "i < used", "i <= used"),
             "SPAN-ELEMENT-BOUNDS"),
            ("different-index", change(read, "i < used", "i < usize(9)"),
             "SPAN-ELEMENT-BOUNDS"),
            ("different-span", change(
                change(read, "let view = array_span(root);",
                       "let all = array_span(root);\n"
                       "        let view = subspan(all, usize(0), usize(3));"),
                "used <= len(view)", "used <= len(all)"), "SPAN-ELEMENT-BOUNDS"),
            ("unreached-upper", change(guard, GUARD,
                                      "cursor < used || used < len(view)"),
             "SPAN-ELEMENT-BOUNDS"),
            ("unreached-index", change(guard, GUARD,
                                      "used < len(view) || cursor < used"),
             "SPAN-ELEMENT-BOUNDS"),
            ("changed-continue", change(subtract, "i + usize(1)",
                                        "usize(0)"), "USIZE-SUBTRACTION-PRECISION"),
            ("unproved-lower", change(subtract, "i = usize(1)",
                                      "i = usize(0)"),
             "USIZE-SUBTRACTION-PRECISION"),
            # The loop variable reaches 256.
            ("changed-conversion", change(
                change(narrow, "u8(used)", "u8(i)"), "i < usize(1)", "i < usize(256)"),
             "NUMERIC-CONVERSION-PRECISION"),
            ("bool-equal", change(guard, f"if ({GUARD})",
                                  "let bounded = used < len(view); "
                                  "if (bounded == true)"),
             "BOOL-COMPARISON-UNSUPPORTED"),
            ("bool-not-equal", change(guard, f"if ({GUARD})",
                                      "let bounded = used < len(view); "
                                      "if (bounded != false)"),
             "BOOL-COMPARISON-UNSUPPORTED"),
        )
        for name, source, code in negatives:
            directory = root / name
            directory.mkdir()
            path = root / (name + ".nl")
            path.write_text(source)
            SUPPORT["reject"](compiler, path, directory, code)


if __name__ == "__main__":
    main(*sys.argv[1:])
