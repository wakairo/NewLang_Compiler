"""Run the fixed local Array write loop and its precision boundaries."""

from pathlib import Path
from tempfile import TemporaryDirectory
import runpy
import sys


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))


def change(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)


def named_replace(source):
    source = source.replace("u8(", "u16(").replace("Array<u8,", "Array<u16,")
    for narrow, wide in enumerate((260, 513, 1026, 2048, 4096, 8200), start=1):
        source = source.replace(f"u16({narrow})", f"u16({wide})")
    return change(
        source,
        "store(element(view, i), u16(0));",
        """let destination = element(view, i);
                let prior = read(destination);
                let old = replace(destination, u16(0));
                let current = read(destination);
                assert(old == prior);
                assert(current == u16(0));""",
    )


def main(compiler, host, sanitizer):
    public = (HERE / "public.nl").read_text()
    boolean = (HERE / "bool-break.nl").read_text()
    no_store = change(boolean, "store(element(s, usize(0)), u8(2));", "unit;")
    no_store = change(no_store, "advanced == u8(1)", "advanced == u8(0)")
    both_edges = change(
        boolean, "break read(element(s, usize(0))) == u8(2);",
        """let old = replace(element(s, usize(0)), u8(3));
                break old == u8(2) && read(element(s, usize(0))) == u8(3);""",
    )
    counts = (HERE / "positive-counts.nl").read_text()
    constant = change(public, "element(view, i)", "element(view, usize(0))")
    short = change(public, "let view = array_span(root);",
                   "let all = array_span(root);\n"
                   "        let view = subspan(all, usize(0), usize(2));")
    other = change(short, "let view = subspan(all, usize(0), usize(2));",
                   "let view = subspan(all, usize(0), usize(3));\n"
                   "        let other = subspan(all, usize(1), usize(3));")
    continuation = change(
        counts,
        "if (i < len(view)) { store(element(view, i), u8(0)); continue(i + usize(1)); } else { break unit; }",
        """let next = if (i < len(view)) {
                store(element(view, i), u8(0));
                i + usize(1)
            } else { break unit; };
            continue(next);""",
    )
    nested = change(
        public, "store(element(view, i), u8(0));",
        """loop (j = usize(0)) {
                if (j < len(view)) {
                    store(element(view, j), u8(0));
                    continue(j + usize(1));
                } else { break unit; }
            };""",
    )
    with TemporaryDirectory(prefix="p2363-") as temp:
        root = Path(temp)
        for name, source in (
            ("public", public),
            ("bool-break", boolean),
            ("bool-break-no-store", no_store),
            ("bool-break-both-edges", both_edges),
            ("constant-cycle", constant),
            ("dynamic-break", change(public, "continue(i + usize(1))", "break unit")),
            ("constant-break", change(constant, "continue(i + usize(1))", "break unit")),
            ("counts", counts),
            ("sole-normal-arm", continuation),
            ("named-replace-u16", named_replace(counts)),
            ("subspan", (HERE / "positive-subspan.nl").read_text()),
            ("read-only-body", (HERE / "read-only-write-loan.nl").read_text()),
        ):
            directory = root / name
            directory.mkdir()
            path = directory / f"{name}.nl"
            path.write_text(source)
            SUPPORT["native"](compiler, host, sanitizer, path, directory)

        for name, source, diagnostic in (
            ("different-extent", change(short, "i < len(view)", "i < len(all)"),
             "SPAN-ELEMENT-BOUNDS"),
            ("different-span-same-length", change(other, "i < len(view)", "i < len(other)"),
             "P7-SINGULAR-REF-PRECISION"),
            ("at-end", change(public, "element(view, i)", "element(view, len(view))"),
             "SPAN-ELEMENT-BOUNDS"),
            ("read-loan", change(public, "loan_write(b)", "loan_read(b)"),
             "P3-WRITE-REF-REQUIRED"),
            ("closed-scope", (HERE / "reject-scope.nl").read_text(), "P8-EXIT-DEPENDENCY"),
            ("recurrence", (HERE / "reject-recurrence.nl").read_text(),
             "USIZE-DIVISION-NONZERO"),
            ("two-owners", (HERE / "reject-two-owners.nl").read_text(),
             "P14-LOOP-PRECISION"),
            ("nested-loop", nested, "P7-SINGULAR-REF-PRECISION"),
        ):
            directory = root / name
            directory.mkdir()
            path = root / f"{name}.nl"
            path.write_text(source)
            SUPPORT["reject"](compiler, path, directory, diagnostic)
            print(f"{name}: {diagnostic} and output preserved", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
