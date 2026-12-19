"""Finite normal loop exits carry the selected package, not a header slot."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
LOOP = runpy.run_path(str(HERE.parent / "p2331/run.py"))
SUM = runpy.run_path(str(HERE.parent / "p2324/run.py"))


def change(source, before, after):
    assert source.count(before) == 1, before
    return source.replace(before, after)


def main(compiler, host, sanitizer):
    single = (HERE / "single.nl").read_text()
    multi = (HERE / "multi.nl").read_text()
    same = change(multi, "Reply::Short(missed)", "Reply::Found(missed)")
    same = change(same, "b == u8(22)", "b == u8(11)")
    whole = change(single, "    loop", "    let saved = Pair{pos:start, tag:octet};\n    loop")
    whole = change(whole, "break Pair{pos:i, tag:octet};", "break saved;")
    empty = change(change(single, "i = start", ""), "pos:i", "pos:start")
    ordered = change(single, "fn collect", """fn position(i: usize) -> usize { i }
fn marker(x: u8) -> u8 { x }
fn collect""")
    ordered = change(ordered, "pos:i, tag:octet", "pos:position(i), tag:marker(octet)")
    crossing = change(single, "    loop", "    let local = octet;\n    loop")
    crossing = change(crossing, "break Pair{pos:i, tag:octet};",
                      "let z = loan_read(local) { |r| break Pair{pos:i, tag:read(r)}; }; break z;")
    with TemporaryDirectory() as tmp:
        root = Path(tmp)

        def case(name, source):
            path = root / (name + ".nl")
            path.write_text(source)
            output = root / name
            output.mkdir()
            return path, output

        for name, source in (
            ("scalar", (HERE / "scalar.nl").read_text()),
            ("single", single), ("empty", empty), ("whole", whole),
            ("multi", multi), ("same", same), ("ordered", ordered),
        ):
            path, output = case(name, source)
            LOOP["native"](compiler, host, sanitizer, path, output)
            if name == "ordered":
                code = (output / "generated.c").read_text()
                trace = []
                for kind in ("size_t", "uint8_t"):
                    ident, = re.findall(rf"^static {kind} nl_fn_(\d+)\([^;\n]+\)\n", code, re.M)
                    trace.append((ident, kind, "scalar"))
                SUM["native"](host, sanitizer, output, "trace",
                              SUM["instrument"](code, trace), ["size_t 513", "uint8_t 81"])

        for name, source, code in (
            ("wrong", change(multi, "break Reply::Short(missed);", "break missed;"),
             "P14-BREAK-TYPE"),
            ("carry", change(multi, "continue(usize(2), u8(83))", "continue(usize(2), i)"),
             "P14-CONTINUE-TYPE"),
            ("crossing", crossing, "P14-CONTROL-CONTEXT"),
            ("live", (HERE.parent / "p2331/live-ref-carry.nl").read_text(),
             "P14-LOOP-PRECISION"),
        ):
            LOOP["reject"](compiler, *case(name, source), code)


if __name__ == "__main__":
    main(*sys.argv[1:])
