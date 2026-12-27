"""replace exchanges the heap array in a place (section 3.2c, #2560).

usage: exchange.py NEWLANGC CC SANITIZER

Each program of RUNS becomes C and checks its own answers. Each one of REFUSED could use a span of an array that is
gone, or a length that is no longer true, or would lose an array."""
import resource
import runpy
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

SUPPORT = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p2331/run.py"))
TEXT = """struct Text { data: HeapArray<u8>, used: usize }
fn end_text(t: Text) -> unit { let Text { data, used } = t; release_heap(data) }
fn grow(t: ref<write,Text>, n: usize) -> bool {
    match try_heap_array<u8>(n) { None => { false }, Some(big) => { release_heap(replace(t@data, big)); true }, }
}
fn size(t: ref<read,Text>) -> usize { len(array_span(t@data)) }
"""
WITH = "match try_heap_array<u8>(usize(@)) { None => { unit }, Some(big) => { "
PUT = "release_heap(replace(t@data, big));"
TWO = "a: ref<write,Text>, b: ref<write,Text>"
LONG = "if (len(array_span(@@data)) < usize(8)) { return unit; } else { unit }; "
LAST = "let s = array_span(@@data); store(element(s, usize(7)), u8(1));"
CALL = "loan_write(t) { |w| f(w) };"


def new(length, body):
    return WITH.replace("@", str(length)) + body + " } }"


def f(body, more=""):
    return f"fn f(t: ref<write,Text>{more}) -> unit {{ {body} }}\n"


def two(body, more=""):
    return f"fn f({TWO}{more}) -> unit {{ {body} }}\n"


def main_(body):
    """The program has a Text t of eight elements and a Text u of four."""
    return (TEXT, "fn main() -> unit { " + new(8, "let t = Text { data: big, used: usize(0) }; " + new(
        4, "let u = Text { data: big, used: usize(0) }; " + body + " end_text(u)") + "; end_text(t)") + " }\n")


def program(functions, body):
    head, rest = main_(body)
    return head + functions + rest


def size(name, length):
    return f"let n_{name} = loan_read({name}) {{ |r| size(r) }}; assert(n_{name} == usize({length}));"


GROWING = """fn enlarge(t: ref<write,Text>, n: usize) -> bool {
    match try_heap_array<u8>(n) {
        None => { false },
        Some(big) => {
            let fits = loan_write(big) { |w|
                let to = array_span(w);
                let from = array_span(t@data);
                if (len(from) <= len(to)) { copy_elements(subspan(to, usize(0), len(from)), from); true } else { false }
            };
            if (fits) { release_heap(replace(t@data, big)); true } else { release_heap(big); false }
        },
    }
}
fn push(t: ref<write,Text>, x: u8) -> bool {
    let at = read(t@used);
    let room = if (at < len(array_span(t@data))) { true }
               else { if (at > usize(1000)) { false } else { enlarge(t, { at * usize(2) } + usize(1)) } };
    if (room) {
        let out = array_span(t@data);
        if (at < len(out)) { store(element(out, at), x); store(t@used, at + usize(1)); true } else { false }
    } else { false }
}
"""
RUNS = {
    "a buffer that grows": program(GROWING, """loan_write(t) { |w| loop (i = usize(0)) {
        if (i >= usize(100)) { break unit; } else { unit };
        let ok = push(w, u8(i)); assert(ok); continue(i + usize(1)); } };
    loan_read(t) { |r| let s = array_span(r@data); let n = len(s); assert(n >= usize(100));
        let x = read(element(s, usize(3))); let y = read(element(s, usize(77))); assert(x == u8(3)); assert(y == u8(77)); };"""),
    "a local array": "fn main() -> unit { " + new(3, "let a = big; " + new(
        5, "let old = loan_write(a) { |w| replace(w, big) }; let n = loan_read(a) { |r| len(array_span(r)) }; "
           "let k = loan_read(old) { |r| len(array_span(r)) }; assert(n == usize(5)); assert(k == usize(3)); "
           "release_heap(old)") + "; release_heap(a)") + " }\n",
    "the loan of a field": program("", new(2, "let old = loan_write(t@data) { |x| replace(x, big) }; release_heap(old);")
                                   + "; " + size("t", 2)),
    "an owner given and returned": program(
        "fn f(t: ref<write,Text>, v: HeapArray<u8>) -> HeapArray<u8> { replace(t@data, v) }\n",
        new(2, "let old = loan_write(t) { |w| f(w, big) }; let n = loan_read(old) { |r| len(array_span(r)) }; "
               "assert(n == usize(8)); release_heap(old);") + "; " + size("t", 2)),
    "the new length": program(f(new(9, PUT + " let s = array_span(t@data); store(element(s, usize(8)), u8(1));")), CALL),
    "a span that has ended": program(f("{ " + LONG.replace("@@", "t@") + LAST.replace("@@", "t@") + " }; "
                                       + new(2, PUT)), CALL + size("t", 2)),
    "on one arm": program(f("if (c) { " + new(2, PUT) + " } else { unit };", ", c: bool"),
                          "loan_write(t) { |w| f(w, false) }; loan_write(u) { |w| f(w, true) }; "
                          + size("t", 8) + size("u", 2)),
    "on each round": program(f("loop (i = usize(1)) { if (i >= usize(6)) { break unit; } else { unit }; "
                               "let ok = grow(t, i); continue(i + usize(1)); }"), CALL + size("t", 5)),
    "put back": program(f(new(2, "let old = replace(t@data, big); release_heap(replace(t@data, old));")),
                        CALL + size("t", 8)),
    "between two places": program(two(new(1, "let x = replace(a@data, big); let y = replace(b@data, x); "
                                             "release_heap(replace(a@data, y));")),
                                  "loan_write(t) { |w| loan_write(u) { |v| f(w, v) } }; " + size("t", 4) + size("u", 8)),
    "two names of one place": program(two(new(1, "let x = replace(a@data, big); release_heap(replace(b@data, x));")),
                                      "loan_write(t) { |w| f(w, w) }; " + size("t", 8)),
    "a span of the other array": program(
        two(LONG.replace("@@", "b@") + "let s = array_span(b@data); let ok = grow(a, usize(1)); "
            "store(element(s, usize(7)), u8(1));"), "loan_write(u) { |v| loan_write(t) { |w| f(v, w) } }; " + size("u", 1)),
    "a struct in a struct": (TEXT + "struct Out { t: Text, k: u32 }\nfn f(o: ref<write,Out>) -> unit { let t = o@t; "
                             "let ok = grow(t, usize(3)); }\nfn main() -> unit { "
                             + new(8, "let y = Text { data: big, used: usize(0) }; let o = Out { t: y, k: u32(1) }; "
                                      "loan_write(o) { |w| f(w) }; let n = loan_read(o) { |r| let q = r@t; size(q) }; "
                                      "assert(n == usize(3)); let Out { t, k } = o; end_text(t)") + " }\n"),
}
IN_USE, BOUNDS, USED = "HEAP-ARRAY-IN-USE", "SPAN-ELEMENT-BOUNDS", "P3-USE-AFTER-CONSUME"
SHORT = "loan_write(t) { |w| f(w, w) };"
REFUSED = {
    # A span or a ref into the array that goes away. The place can have two names, or lie in a caller.
    "span": (f("let s = array_span(t@data); " + new(2, PUT)), CALL, IN_USE),
    "part": (f("let s = subspan(array_span(t@data), usize(0), usize(0)); " + new(2, PUT)), CALL, IN_USE),
    "element": (f(LONG.replace("@@", "t@") + "let e = element(array_span(t@data), usize(1)); " + new(2, PUT)), CALL, IN_USE),
    "one of two": (two("let s = array_span(b@data); let ok = grow(a, usize(1)); let n = len(s);"), SHORT, IN_USE),
    "span argument": (f("let ok = grow(t, usize(1)); let n = len(s);", ", s: span<read,u8>"),
                      "loan_write(t) { |w| f(w, array_span(w@data)) };", IN_USE),
    "element argument": (f("let ok = grow(t, usize(1)); store(e, u8(1));", ", e: ref<write,u8>"),
                         "loan_write(t) { |w| f(w, element(array_span(w@data), usize(0))) };", IN_USE),
    "span of a caller": ("fn g(t: ref<write,Text>) -> bool { grow(t, usize(1)) }\n"
                         + f("let s = array_span(t@data); let ok = g(t); let n = len(s);"), CALL, IN_USE),
    "between operands": (f(LONG.replace("@@", "t@") + "let x = read(element(array_span(t@data), "
                           "{ let ok = grow(t, usize(2)); usize(0) }));"), CALL, IN_USE),
    "between arguments": ("fn g(s: span<read,u8>, b: bool) -> unit { unit }\n"
                          + f("g(array_span(t@data), grow(t, usize(2)))"), CALL, IN_USE),
    # A length from before the exchange.
    "old length": (f(LONG.replace("@@", "t@") + "let ok = grow(t, usize(2)); " + LAST.replace("@@", "t@")), CALL, BOUNDS),
    "old length of one arm": (f(LONG.replace("@@", "t@") + "if (c) { let ok = grow(t, usize(2)); } else { unit }; "
                                + LAST.replace("@@", "t@"), ", c: bool"), "loan_write(t) { |w| f(w, true) };", BOUNDS),
    "old length in a loop": (f(LONG.replace("@@", "t@") + "loop (i = usize(0)) { if (i >= usize(8)) { break unit; } "
                               "else { unit }; store(element(array_span(t@data), i), u8(1)); "
                               "let ok = grow(t, usize(1)); continue(i + usize(1)); }"), CALL, BOUNDS),
    "old length after a loop": (f(LONG.replace("@@", "t@") + "loop (i = usize(0)) { if (i >= usize(1)) { break unit; } "
                                  "else { unit }; let ok = grow(t, usize(1)); continue(i + usize(1)); }; "
                                  + LAST.replace("@@", "t@")), CALL, BOUNDS),
    "old length of one of two": (two(LONG.replace("@@", "b@") + "let ok = grow(a, usize(1)); " + LAST.replace("@@", "b@")),
                                 SHORT, BOUNDS),
    # An array that nobody releases, or that two would.
    "lost": (f(new(2, "let old = replace(t@data, big);")), CALL, "P5-SCOPE-OBLIGATION"),
    "dropped": (f(new(2, "replace(t@data, big);")), CALL, "P5-DISCARDABLE-REQUIRED"),
    "released twice": (f(new(2, PUT + " release_heap(big);")), CALL, USED),
    "lost on one arm": (f(new(2, "if (c) { " + PUT + " } else { unit }"), ", c: bool"),
                        "loan_write(t) { |w| f(w, true) };", "P6-AVAILABILITY-JOIN"),
    "swap": (two("swap(a@data, b@data);"), SHORT, "HEAP-ARRAY-EXCHANGE"),
    "whole": (f("end_text(replace(t, x))", ", x: Text"), "", "HEAP-ARRAY-EXCHANGE"),
}


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2557-exchange-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name.replace(" ", "-")
            directory.mkdir()
            path = Path(tmp) / f"{directory.name}.nl"
            path.write_text(text)
            return path, directory

        def refuse(item):
            name, (functions, body, code) = item
            SUPPORT["reject"](compiler, *case("no " + name, program(functions, body)), code)

        with ThreadPoolExecutor(2) as pool:
            list(pool.map(lambda i: SUPPORT["native"](compiler, host, sanitizer, *case(*i)), RUNS.items()))
            list(pool.map(refuse, REFUSED.items()))


if __name__ == "__main__":
    main(*sys.argv[1:])
