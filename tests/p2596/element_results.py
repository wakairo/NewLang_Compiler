"""A ref to an element of a fixed Array, lent to a function that gives back an Option or a product (#2596).

A function that gave back a number took the same ref before, so each program is checked with the three results: the
answer is the same, and a program that runs gives the values of the comments. The refused ones believe a number that the
function may have replaced: through the ref, through a second ref to the same element, or through a span over it."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2331"))
from run import native, reject

# the type, how the function makes it from a number, how the caller reads the number back
RESULTS = {
    "number": ("usize", "%s", "v"),
    "option": ("Option<usize>", "Option<usize>::Some(%s)", "match v { None => { usize(0) }, Some(n) => { n }, }"),
    "product": ("Pair", "Pair { first: %s, second: usize(5) }", "v@first"),
}
TEXT = """struct Pair { first: usize, second: usize }
fn f(%(takes)s) -> %(type)s {
    %(does)s
    %(made)s
}
fn run(i: usize) -> usize {
    let a = Array<usize,4> { usize(1), usize(2), usize(3), usize(0) };
    %(call)s
}
fn main() -> unit {
    let got = run(usize(1));
    assert(got == usize(%(want)s));
}
"""
ONE, TWO, SOME = ("element(array_span(z), %s)" % at for at in ("usize(1)", "usize(2)", "i"))
READ = ("r: ref<read,usize>", "let x = read(r);")
WRITE = ("r: ref<write,usize>", "let x = replace(r, usize(9));")
BOTH = ("r: ref<write,usize>, s: ref<write,usize>", "let o = replace(r, usize(9)); let x = replace(s, usize(8));")
SPAN = ("r: ref<write,usize>, s: span<read,usize>",
        "let o = replace(r, usize(9)); let x = if (usize(1) < len(s)) { read(element(s, usize(1))) } else { usize(0) };")
LEND = "let v = loan_%s(a) { |z| f(%s) }; let n = %s;"
AGAIN = "let w = loan_read(a) { |z| read(element(array_span(z), usize(1))) };"
# An index is proven only by a number that the check still knows.
TABLE = ("let t = Array<u8,%d> { %s }; "
         "let e = loan_read(t) { |z| read(element(array_span(z), w)) };")


def table(size):
    return TABLE % (size, ", ".join(["u8(0)"] * size))


# name: the function, how it is lent, what follows, and the number, or None where the check refuses
CASES = {
    "read": (READ, ("read", ONE), "n", 2),
    "write": (WRITE, ("write", ONE), AGAIN + " { n * usize(10) } + w", 29),
    "same-twice": (BOTH, ("write", ONE + ", " + ONE), AGAIN + " { n * usize(10) } + w", 98),
    "two": (BOTH, ("write", ONE + ", " + TWO), AGAIN + " { n * usize(10) } + w", 39),
    "under-span": (SPAN, ("write", ONE + ", array_span(z)"), "n", 9),
    "beside-span": (SPAN, ("write", TWO + ", array_span(z)"), "n", 2),
    "unknown": (WRITE, ("write", SOME), "n", 2),
    "index-kept": (WRITE, ("write", TWO), AGAIN + table(4) + " w", 2),
    "index-replaced": (WRITE, ("write", ONE), AGAIN + table(4) + " w", None),
    "index-same-twice": (BOTH, ("write", ONE + ", " + ONE), AGAIN + table(4) + " w", None),
    "index-second": (BOTH, ("write", TWO + ", " + ONE), AGAIN + table(4) + " w", None),
    "index-under-span": (SPAN, ("write", ONE + ", array_span(z)"), "let w = n; " + table(4) + " w", None),
    "index-unknown": (WRITE, ("write", SOME), AGAIN + table(4) + " w", None),
}


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2596-element-results-") as temporary:
        root = Path(temporary)
        for name, ((takes, does), (access, given), after, want) in CASES.items():
            for result, (kind, made, back) in RESULTS.items():
                # An unknown index has to be inside first.
                body = LEND % (access, given, back) + " " + after
                if given is SOME:
                    body = "if (i < usize(4)) { " + body + " } else { usize(77) }"
                path, folder = root / f"{name}-{result}.nl", root / f"{name}-{result}"
                path.write_text(TEXT % {"takes": takes, "type": kind, "does": does, "made": made % "x", "call": body,
                                        "want": want or 0})
                folder.mkdir()
                if want is None:
                    reject(compiler, path, folder, "SPAN-ELEMENT-BOUNDS")
                else:
                    native(compiler, host, sanitizer, path, folder)


if __name__ == "__main__":
    main(*sys.argv[1:])
