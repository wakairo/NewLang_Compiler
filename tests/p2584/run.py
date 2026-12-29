"""More than one refusal from one check (#2584).

run.py NEWLANGC: the flag never changes the verdict or the first diagnostic,
and each case reports exactly the places that are written with it.
"""
import ctypes
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ADD, SUB = "USIZE-ADDITION-PRECISION", "USIZE-SUBTRACTION-PRECISION"
MUL, DIV = "USIZE-MULTIPLICATION-PRECISION", "USIZE-DIVISION-NONZERO"
NUM, FIT = "INTEGER-ARITHMETIC-PRECISION", "NUMERIC-CONVERSION-PRECISION"
AT, PART = "SPAN-ELEMENT-BOUNDS", "SPAN-SUBSPAN-BOUNDS"
SAME, RAW = "SPAN-COPY-LENGTH", "RAW-BOUNDS"

# The source, the refusals in their order, and texts that have to be shown.
CASES = {
    "arithmetic": (
        "fn f(a: usize, b: usize) -> usize {\n"
        "    let c = a + b;\n"
        "    let d = c * b;\n"
        "    d - a\n}\n",
        [(2, ADD), (3, MUL), (4, SUB)],
        ["a + b must fit in usize", "a must be at most d", "assert(a <= d);"],
    ),
    "one finding is enough for the same condition": (
        "fn f(s: span<read,u8>, i: usize) -> u8 {\n"
        "    let a = read(element(s, i));\n"
        "    let b = read(element(s, i));\n"
        "    if (a < b) { a } else { b }\n}\n",
        [(2, AT)],
        ["i must be below len(s)", "assert(i < len(s));"],
    ),
    # The copy has more text by then. Only what the author wrote is shown.
    "the words of the source": (
        "fn f(a: u8, b: u8, c: u8) -> u8 { a % { b / c } - a / b }\n"
        "fn g(a: u64, s: usize) -> u8 { u8(a << s) }\n",
        # With b / c != 0, b is not 0 either.
        [(1, NUM), (1, NUM), (1, NUM),
         (2, "INTEGER-SHIFT-PRECISION"), (2, FIT)],
        ["{ b / c } must not be 0", "assert({ b / c } != u8(0));",
         "a / b must be at most a % { b / c }", "assert(s < usize(64));",
         "let part = a << s; assert(part <= u64(255));"],
    ),
    "the next function": (
        "fn f(a: usize, b: usize) -> usize { a / b }\n"
        "fn g(a: usize) -> usize { let b = f(a, a); b + a }\n"
        "fn h(x: u32) -> u8 { u8(x) }\n",
        [(1, DIV), (2, ADD), (3, FIT)],
        ["b must not be 0", "x must fit in u8"],
    ),
    "spans": (
        "fn f(d: span<write,u8>, s: span<read,u8>, i: usize, n: usize) -> u8 {\n"
        "    let k = first(subspan(s, i, n));\n"
        "    copy_elements(d, s);\n"
        "    k\n}\n"
        "fn first(s: span<read,u8>) -> u8 {\n"
        "    if (usize(0) < len(s)) { read(element(s, usize(0))) } else { u8(0) }\n}\n",
        [(2, PART), (3, SAME)],
        ["i + n must be at most len(s)", "len(d) must equal len(s)"],
    ),
    "a signed type and a moved operand": (
        "fn f(x: i32, y: i32, w: u32) -> i32 {\n"
        "    let q = u8(87) + u8(w);\n"
        "    let z = x + y;\n"
        "    z / y\n}\n",
        [(2, FIT), (2, NUM), (3, NUM), (4, NUM)],
        ["x + y must fit in i32", "assert(part <= u8(168));", "y must not be 0"],
    ),
    "on the right of &&": (
        "fn f(s: span<read,u8>, i: usize) -> bool {\n"
        "    i < usize(9) && read(element(s, i)) == u8(3)\n}\n"
        "fn g(a: usize) -> usize { a - usize(1) }\n",
        [(2, AT), (4, SUB)],
        ["the comparisons on the left do not say so"],
    ),
    "the reading that is reported is the one that is continued": (
        "fn f(s: span<read,u8>, n: usize, c: bool) -> usize {\n"
        "    let b = loop (z = usize(0)) {\n"
        "        if (z < usize(0)) { continue(z + usize(1)); } else { break z; }\n"
        "    };\n"
        "    let k = { loop (i = usize(0), k = usize(0)) { if (c) {\n"
        "        if (read(element(s, i)) == u8(0)) { continue(i + usize(1), k); }\n"
        "        else { continue(i + usize(1), k + usize(1)); }\n"
        "    } else { break k; } } };\n"
        "    let g = len(s) - k;\n"
        "    k\n}\n",
        [(6, AT)],
        ["i must be below len(s)"],
    ),
    "raw bytes": (
        "fn f(k: usize, v: u8) -> unit {\n"
        "    match try_allocate_one<u32>() { None => { unit }, Some(one) => {\n"
        "        let OneBacking { allocation, raw } = one;\n"
        "        loan_read(raw) { |s| storage_write_byte(s, k, byte(v)) };\n"
        "        deallocate(allocation, raw)\n    } }\n}\n",
        [(4, RAW)],
        ["k must be below storage_len(s)"],
    ),
    "a place that nothing repairs ends its function only": (
        "fn f(a: usize) -> usize { let b = a / usize(0); b - a }\n"
        "fn g(a: usize) -> usize { let b = f(a); b + a }\n",
        [(1, "USIZE-DIVISION-ZERO"), (2, ADD)],
        ["the rest of f is not checked further"],
    ),
    "an unknown type keeps nothing else from being checked": (
        "fn f(a: Missing, b: usize) -> usize { b + b }\n"
        "fn g(a: usize) -> usize { a + usize(1) }\n"
        "struct T { m: Missing }\n"
        "fn h(t: ref<read,T>) -> usize { let n = usize(3); n / usize(0) }\n",
        [(3, "P3-UNKNOWN-TYPE"), (2, ADD)],
        [],
    ),
    "a quotient tells the bound of the whole": (
        "fn f(a: usize) -> u8 { u8(a / usize(256)) }\n",
        [(1, FIT)],
        ["so a must be at most usize(65535)"],
    ),
    "a call of a function that is left has a result": (
        "struct R { a: usize }\n"
        "fn f(a: usize) -> R { let b = a / usize(0); R { a: b } }\n"
        "fn g(a: usize) -> usize { a + usize(1) }\n",
        [(2, "USIZE-DIVISION-ZERO"), (3, ADD)],
        [],
    ),
}
MANY = "fn f(%s) -> usize {\n%s    usize(0)\n}\n" % (
    ", ".join(f"a{i}: usize" for i in range(8)),
    "".join(f"    let b{i} = a{i} - usize(3);\n" for i in range(8)),
)
RIGHT = "fn f(a: usize, b: usize) -> usize { if (b < a) { a - b } else { b } }\n"
DOT_LEN = {
    "array length": (
        "fn main() -> unit {\n"
        "    let x = Array<u8,2>{u8(1), u8(2)};\n"
        "    let n = %s;\n"
        "    assert(n == usize(2));\n}\n",
        "loan_read(x) { |r| len(array_span(r)) }",
        3,
    ),
    "field named len": (
        "struct Counts { len: usize }\n"
        "fn main() -> unit {\n"
        "    let x = Counts{len: usize(2)};\n"
        "    let n = %s;\n"
        "    assert(n == usize(2));\n}\n",
        "x@len",
        4,
    ),
}
USIZE_MAX = ctypes.c_size_t(-1).value
PROOF_NOTES = (
    ("usize", "x + usize(1)", ADD, f"x <= usize({USIZE_MAX - 1})"),
    ("u8", "u8(3) * x", NUM, "x <= u8(85)"),
    ("u16", "x - u16(3)", NUM, "x >= u16(3)"),
)
PLACE = re.compile(r"^[^:\n]*:(\d+):\d+-\d+:\d+: error\([a-z]+\)\[([^]]+)\]", re.M)


def main(compiler):
    wrong = []
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory, "case.nl")

        def run(*arguments):
            r = subprocess.run([compiler, *arguments], cwd=directory,
                               capture_output=True, text=True, timeout=300)
            return r.returncode, r.stdout, r.stderr

        def expect(name, got, want):
            if got != want:
                wrong.append(f"{name}: {got!r}, not {want!r}")

        for name, (source, places, texts) in CASES.items():
            path.write_text(source)
            before = run("--check", path.name)
            after = run("--check", "--errors=some", path.name)
            expect(name + ", verdict", after[:2], before[:2])
            expect(name + ", first", after[2][:len(before[2])], before[2])
            expect(name, [(int(l), c) for l, c in PLACE.findall(after[2])],
                   places)
            for text in texts:
                expect(f"{name}, {text}", text in after[2], True)
            expect(name + ", one", run("--check", "--errors=one", path.name),
                   before)
            # The entry that writes C refuses it too, and writes nothing.
            status = run("--emit-c-library", "--errors=some", "out", path.name)[0]
            expect(name + ", C", (status, sorted(p.name for p in
                                                 Path(directory).iterdir())),
                   (before[0], [path.name]))
        for name, (source, valid, line) in DOT_LEN.items():
            path.write_text(source % "x.len")
            plain = run("--check", path.name)
            expect(name + ", verdict", plain[:2], (3, ""))
            expect(name + ", location", PLACE.findall(plain[2]),
                   [(str(line), "SOURCE-DOT-RESERVED")])
            advice = "Use `value@len` for a field named `len`, or `len(span)`"
            expect(name + ", advice", advice in plain[2], True)
            for entry in [("--check",), ("--emit-c17-to", "out.c"),
                          ("--emit-c-library", "out")]:
                found = run("--errors=some", *entry, path.name)
                expect(f"{name}, {entry}, verdict", found[:2], plain[:2])
                expect(f"{name}, {entry}, first", found[2].startswith(plain[2]),
                       True)
                expect(f"{name}, {entry}, edit", "fix:" in found[2], False)
            expect(name + ", outputs", sorted(p.name for p in
                                             Path(directory).iterdir()),
                   [path.name])
            path.write_text(source % valid)
            expect(name + ", ordinary spelling", run("--check", path.name),
                   (0, "", ""))
        for kind, expression, code, bound in PROOF_NOTES:
            function = f"fn f(x: {kind}) -> {kind}"
            path.write_text(f"{function} {{ {expression} }}\n")
            plain = run("--check", path.name)
            expect(expression + ", verdict", plain[:2], (3, ""))
            expect(expression + ", code", PLACE.findall(plain[2]), [("1", code)])
            expect(expression + ", bound", f"`assert({bound});`" in plain[2], True)
            expect(expression + ", edit", "fix:" in plain[2], False)
            output = Path(directory, "out.c")
            output.write_text("previous output\n")
            c17 = run("--emit-c17-to", output.name, path.name)
            expect(expression + ", C17", c17, plain)
            expect(expression + ", retained output", output.read_text(), "previous output\n")
            output.unlink()
            path.write_text(f"{function} {{ assert({bound}); {expression} }}\n")
            expect(expression + ", guarded", run("--check", path.name), (0, "", ""))
        intervals = [
            ("fn f(x: i32, y: i32) -> i32 { "
             "if (x >= i32(-100) && x <= i32(400)) { x + y } else { i32(0) } }",
             "[-100, 400]", "[-2147483648, 2147483647]", "+", "i32"),
            ("fn f(x: i64) -> i64 { x * i64(-1) }",
             "[-9223372036854775808, 9223372036854775807]", "[-1, -1]", "*", "i64"),
            ("struct S { n: u8 }\nfn pass(x: u8) -> u8 { x }\n"
             "fn f(r: ref<read,S>, y: u8) -> u8 { read(r@n) + pass(y) }",
             "[0, 255]", "[0, 255]", "+", "u8"),
        ]
        for source, left, right, operation, kind in intervals:
            path.write_text(source + "\n")
            plain = run("--check", path.name)
            expect(kind + ", interval refusal", plain[:2], (3, ""))
            words = f"left operand is bounded by {left} and the right operand by {right}"
            expect(kind + ", proved intervals", words in plain[2], True)
            expect(kind + ", obligation", f"`left {operation} right` fits in {kind}" in plain[2],
                   True)
            expect(kind + ", no assertion suggestion", "check this bound" in plain[2], False)
        path.write_text(MANY)
        for flag, count in ("one", 1), ("some", 5):
            out = run("--check", f"--errors={flag}", path.name)[2]
            expect(f"{flag} of eight", len(PLACE.findall(out)), count)
        path.write_text(RIGHT)
        expect("a right program", run("--check", "--errors=some", path.name),
               (0, "", ""))
    print("\n".join(wrong) or f"{len(CASES) + len(DOT_LEN) + len(PROOF_NOTES) + len(intervals) + 2} cases")
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main(str(Path(sys.argv[1]).resolve())))
