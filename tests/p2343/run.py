"""Check ordinary scalar control and actual Array reads inside lexical loans."""

from pathlib import Path
import resource
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "p2331"))
from run import native, reject


def count_source(mode, integer, extent):
    limit = "n"
    if extent:
        limit = "len(view)" if integer == "usize" else "u32(len(view))"
    count = 4 if extent else 5
    zero = 4 if extent else 0
    return f"""fn count(input: Array<u8,4>, n: {integer}) -> {integer} {{
    loan_{mode}(input) {{ |root|
        let view = array_span(root);
        let limit = {limit};
        loop (i = {integer}(0)) {{
            if (i < limit) {{ continue(i + {integer}(1)); }} else {{ break i; }}
        }}
    }}
}}
fn main() -> unit {{
    let input = Array<u8,4>{{u8(19), u8(37), u8(73), u8(255)}};
    let empty = count(input, {integer}(0));
    let full = count(input, {integer}(5));
    assert(empty == {integer}({zero}));
    assert(full == {integer}({count}));
    unit
}}
"""


def outer_loop_source(mode):
    return f"""fn widen(value: u8) -> usize {{ usize(value) }}
fn count(input: Array<u8,2>, index: usize, limit: usize) -> usize {{
    let start = widen(loan_{mode}(input) {{ |root|
        let view = array_span(root);
        if (index < len(view)) {{ read(element(view, index)) }} else {{ u8(0) }}
    }});
    loop (i = start) {{
        if (i < limit) {{ continue(i + usize(1)); }} else {{ break i; }}
    }}
}}
fn main() -> unit {{
    let input = Array<u8,2>{{u8(17), u8(255)}};
    let first = count(input, usize(0), usize(19));
    let second = count(input, usize(1), usize(19));
    let end = count(input, usize(2), usize(19));
    assert(first == usize(19));
    assert(second == usize(255));
    assert(end == usize(19));
    unit
}}
"""


def cross_loan_exit(terminator):
    return f"""fn count(input: Array<u8,2>) -> usize {{
    loop (i = usize(0)) {{
        loan_read(input) {{ |root| {terminator} }}
    }}
}}
fn main() -> unit {{ unit }}
"""


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    scan = (HERE / "scan.nl").read_text()
    with TemporaryDirectory(prefix="p2343-loan-values-") as tmp:
        root = Path(tmp)

        def case(name):
            directory = root / name
            directory.mkdir()
            return directory

        def source(name, text):
            path = root / f"{name}.nl"
            path.write_text(text)
            return path

        for name in ("scan", "scan-per-iteration-loan", "carry-rotation", "scan-fault"):
            native(compiler, host, sanitizer, HERE / f"{name}.nl", case(name))

        for mode in ("read", "write"):
            for integer in ("usize", "u32"):
                for extent in (False, True):
                    name = f"{mode}-{integer}-{'extent' if extent else 'formal'}"
                    path = source(name, count_source(mode, integer, extent))
                    native(compiler, host, sanitizer, path, case(name))
            name = f"{mode}-outer-loop"
            path = source(name, outer_loop_source(mode))
            native(compiler, host, sanitizer, path, case(name))

        for name, text in (
            ("scan-write-loan", scan.replace("loan_read(input)", "loan_write(input)", 1)),
            ("scan-widened-marker", scan.replace("{ value == u8(73) }", "{ usize(value) == usize(73) }")),
        ):
            native(compiler, host, sanitizer, source(name, text), case(name))

        for name, text, diagnostic in (
            ("wrong-index", scan.replace("element(view, i)", "element(view, start)"), "SPAN-ELEMENT-BOUNDS"),
            ("inclusive-edge", scan.replace("i < len(view)", "i <= len(view)"), "SPAN-ELEMENT-BOUNDS"),
            ("fallthrough", scan.replace("else { break i; }", "else { unit }"), "P14-BODY-FALLTHROUGH"),
            ("break-across-loan", cross_loan_exit("break i;"), "P14-CONTROL-CONTEXT"),
            ("continue-across-loan", cross_loan_exit("continue(i);"), "P14-CONTROL-CONTEXT"),
            ("nested-through-loan", (HERE / "nested-through-loan.nl").read_text(), "USIZE-ADDITION-PRECISION"),
            ("changing-backedge", """fn count(input: Array<u8,2>, n: usize) -> usize {
    loan_write(input) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < n) {
                store(element(view, usize(0)), u8(97));
                continue(i + usize(1));
            } else { break i; }
        }
    }
}
fn main() -> unit { unit }
""", "P14-LOOP-PRECISION"),
            ("nonrepresentable", """fn main() -> unit {
    let input = Array<u8,2>{u8(17), u8(23)};
    let wide = u32(256);
    loan_read(input) { |root| u8(wide) };
    unit
}
""", "NUMERIC-CONVERSION-RANGE"),
        ):
            reject(compiler, source(name, text), case(name), diagnostic)

        for name, diagnostic in (
            ("array-element-escape", "P8-EXIT-DEPENDENCY"),
            ("array-read-mode", "P3-WRITE-REF-REQUIRED"),
        ):
            path = HERE.parent / "p2338" / f"{name}.nl"
            reject(compiler, path, case(name), diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
