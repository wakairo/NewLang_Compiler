"""Check span element bounds composed from the reached comparisons."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
READ = "read(element(view, cursor))"
ORACLE = "assert(r == u8(3));"


def change(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def endpoints(source):
    return change(source, ORACLE, """assert(r == u8(3));
    let last = read_at(a, usize(8), usize(7));
    assert(last == u8(8));
    let end = read_at(a, usize(8), usize(8));
    assert(end == u8(0));
    let invalid_extent = read_at(a, usize(9), usize(7));
    assert(invalid_extent == u8(0));
    let empty = read_at(a, usize(0), usize(0));
    assert(empty == u8(0));""")


def main(compiler, host, sanitizer):
    r2 = (HERE / "r2.nl").read_text()
    r3 = (HERE / "r3.nl").read_text()
    copied = (HERE / "copied-bound.nl").read_text()
    direct = change(r2, READ,
                    "if (cursor < len(view)) { " + READ + " } else { u8(0) }")
    inline = change(r2, "        let view = array_span(root);\n", "")
    inline = change(inline, "len(view)", "len(array_span(root))")
    inline = change(inline, "element(view, cursor)",
                    "element(array_span(root), cursor)")
    original_arms = """        if (used <= len(view)) {
            if (cursor < used) { read(element(view, cursor)) } else { u8(0) }
        } else { u8(0) }"""
    reversed_arms = change(r2, original_arms, """        if (cursor >= used || used > len(view)) {
            u8(0)
        } else { read(element(view, cursor)) }""")
    subspan = change(r2, "let view = array_span(root);",
                     "let all = array_span(root);\n        let view = subspan(all, usize(2), usize(4));")
    subspan_oracle = """assert(r == u8(5));
    let last = read_at(a, usize(4), usize(3));
    assert(last == u8(6));
    let too_long = read_at(a, usize(5), usize(0));
    assert(too_long == u8(0));"""
    unguarded_join = change(r2, original_arms, """        if (used <= len(view)) { unit } else { unit };
        if (cursor < used) { read(element(view, cursor)) } else { u8(0) }""")
    different_upper = change(
        change(r2, ", cursor: usize)", ", cursor: usize, other: usize)"),
        "cursor < used", "cursor < other")
    different_upper = change(different_upper, "usize(3), usize(2)",
                             "usize(3), usize(2), usize(9)")
    inclusive = change(r2, "cursor < used", "cursor <= used")
    at_end = change(inclusive, "usize(3), usize(2)", "usize(8), usize(8)")
    last = change(inclusive, "used <= len(view)", "used < len(view)")
    last = change(last, "usize(3), usize(2)", "usize(7), usize(7)")
    last = change(last, ORACLE, "assert(r == u8(8));")
    shadowed = change(r2, READ, "let cursor = usize(8); " + READ)

    with TemporaryDirectory(prefix="p2367-") as temp:
        root = Path(temp)
        for path in (HERE / "r2.nl", HERE / "r3.nl", HERE / "copied-bound.nl"):
            output = root / path.stem
            output.mkdir()
            SUPPORT["native"](compiler, host, sanitizer, path, output)
        for name, source in (
            ("direct-guard", direct),
            ("inclusive-last-index", last),
            ("span-length-endpoints", endpoints(r2)),
            ("literal-length-endpoints", endpoints(r3)),
            ("copied-length-endpoints", endpoints(copied)),
            ("inline-whole-span", endpoints(inline)),
            ("false-edge", endpoints(reversed_arms)),
            ("subspan-offset", change(subspan, ORACLE, subspan_oracle)),
        ):
            directory = root / name
            directory.mkdir()
            path = root / (name + ".nl")
            path.write_text(source)
            SUPPORT["native"](compiler, host, sanitizer, path, directory)

        for name, source in (
            ("inclusive-at-end", at_end),
            ("missing-bound", change(r2, "used <= len(view)", "used > usize(0)")),
            ("equal-to-length", change(r2, "cursor < used", "cursor == used")),
            ("longer-span", change(subspan, "used <= len(view)", "used <= len(all)")),
            ("shadowed-index", shadowed),
            ("different-upper", different_upper),
            ("unreached-bound", change(r2, "used <= len(view)", "used > len(view)")),
            ("two-normal-arms", unguarded_join),
        ):
            directory = root / name
            directory.mkdir()
            path = root / (name + ".nl")
            path.write_text(source)
            SUPPORT["reject"](compiler, path, directory, "SPAN-ELEMENT-BOUNDS")


if __name__ == "__main__":
    main(*sys.argv[1:])
