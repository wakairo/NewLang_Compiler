"""One effect, relation or premise of a function that decides whether its caller is right (#2596, by Track F).

usage: effects.py NEWLANGC [wide]

Each case is a pair of programs that differ in one place of a function. One has an effect (or a wrong relation, or a
call that breaks a premise), and then a step of the caller can fail: it has to be refused. The other one does not. A
summary that forgets the effect tells the same of both, so the first one would be accepted. The expected answers are written
here, and do not come from a compiler. The other program is safe, but some are beyond what the compiler proves. The pair
shows nothing then, so the number of the accepted ones may not fall.

With `wide`, the function has a loop as well that only the wide search proves, so its summary comes from that search. This
tries only the first way of each case."""
import json
import re
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

newlangc = sys.argv[1]
TYPES = """struct P { i: usize, j: usize }
struct Q { p: P, k: usize }
sum V { A(usize), B, }
struct T { data: HeapArray<usize>, used: usize }
struct T2 { t: T, k: usize }
struct Node { next: Option<ptr<Node>>, payload: usize }
unchecked extern(c) fn outside(a: ref<write,usize>) -> unit;
"""
MAIN = "fn main() -> unit { unit }\n"
MORE, GIVEN = ", c: bool, n: usize", ", c, n"
CALL = re.compile(r"(?<![\w)])@")  # the place of the call in a caller; with a name before it, `@` selects a field

ARRAY = "let g = Array<usize,4>{usize(1), usize(1), usize(1), usize(1)}; "
ONE = "let r = usize(1); loan_write(r) { |z| @ }; let q = usize(9) / r;"
PAIR = "let r = P { i: usize(1), j: usize(1) }; loan_write(r) { |z| @ }; let q = { let w = r@i; usize(9) / w };"
THIRD = "let v = loan_read(r) { |z| usize(9) / read(element(array_span(z), usize(2))) };"
ARRAYS = "let r = g; loan_write(r) { |z| @ }; " + THIRD
ARM = "let r = V::A(usize(1)); loan_write(r) { |z| match z { A(k) => { @; let q = read(k); unit }, B => { unit }, } };"


def heap(use, none="unit"):
    return f"match try_heap_array<usize>(usize(4)) {{ None => {{ {none} }}, Some(hb) => {{ {use} }}, }};"


def table(use):
    return heap(f"let t = T {{ data: hb, used: usize(1) }}; {use} let T {{ data, used }} = t; release_heap(data); unit")


def node(use, late=""):
    return ("match try_allocate_one<Node>() { None => { unit }, Some(w1) => { "
            "let OneBacking { allocation: a, raw } = w1; let s = into_slot<Node>(raw); let d = lifetime_domain(); "
            "let p = loan_read(d) { |x| initialize(s, Node { next: Option<ptr<Node>>::None, payload: usize(7) }, x) }; "
            f"{use} let k = loan_exclusive_read(d) {{ |x| destroy(p, x) }}; {late}let f = erase_slot<Node>(k); "
            "finalize_domain(d); deallocate(a, f); unit }, };")


def exchange(place, size=4):
    return (f"match try_heap_array<usize>(usize({size})) {{ None => {{ unit }}, "
            f"Some(hb) => {{ release_heap(replace({place}, hb)); unit }}, }};")


# the name, the parameters, the arguments, the effect, what stands there without it, and the caller
EFFECTS = [
    ("the place of a ref", "a: ref<write,usize>", "z", "store(a, usize(0));", "", ONE),
    ("replace", "a: ref<write,usize>", "z", "let o = replace(a, usize(0));", "", ONE),
    ("a field", "a: ref<write,P>", "z", "store(a@i, usize(0));", "store(a@j, usize(0));", PAIR),
    ("a field with the whole", "a: ref<write,P>", "z", "store(a, P { i: usize(0), j: usize(1) });", "", PAIR),
    ("an inner field", "a: ref<write,Q>", "z", "let w = a@p; store(w@j, usize(0));",
     "let w = a@p; store(w@i, usize(0));",
     "let r = Q { p: P { i: usize(1), j: usize(1) }, k: usize(1) }; loan_write(r) { |z| @ }; "
     "let q = { let w = r@p; let u = w@j; usize(9) / u };"),
    ("an element", "a: ref<write,usize>", "element(array_span(z), usize(2))", "store(a, usize(0));", "", ARRAYS),
    ("an element of a whole", "a: ref<write,Array<usize,4>>", "z",
     "store(element(array_span(a), usize(2)), usize(0));", "", ARRAYS),
    ("an unknown element", "a: ref<write,Array<usize,4>>", "z",
     "store(element(array_span(a), n % usize(4)), usize(0));", "", ARRAYS),
    ("an element of a span", "a: span<write,usize>", "array_span(z)",
     "if (usize(2) < len(a)) { store(element(a, usize(2)), usize(0)); } else { unit };", "", ARRAYS),
    ("a copy to a span", "a: span<write,usize>, b: span<read,usize>", "array_span(z), array_span(y)",
     "if (len(a) == len(b)) { copy_elements(a, b); } else { unit };", "",
     "let r = g; let o = Array<usize,4>{usize(0), usize(0), usize(0), usize(0)}; "
     "loan_write(r) { |z| loan_read(o) { |y| @ } }; " + THIRD),
    ("swap", "a: ref<write,usize>, b: ref<write,usize>", "z, y", "swap(a, b);", "",
     "let r = usize(1); let o = usize(0); loan_write(r) { |z| loan_write(o) { |y| @ } }; let q = usize(9) / r;"),
    ("the arm of a sum", "a: ref<write,V>", "z", "store(a, V::B);", "",
     "let r = V::A(usize(1)); loan_write(r) { |z| @ }; let w = match r { A(k) => { usize(1) }, B => { usize(0) }, }; "
     "let q = usize(9) / w;"),
    ("the payload of a sum", "a: ref<write,V>", "z",
     "match a { A(k) => { store(k, usize(0)); unit }, B => { unit }, };", "",
     "let r = V::A(usize(1)); loan_write(r) { |z| @ }; "
     "let q = match r { A(k) => { usize(9) / k }, B => { usize(1) }, };"),
    ("a relation of the caller", "a: ref<write,usize>", "z", "store(a, n);", "",
     "let r = m; if (m <= r) { loan_write(r) { |z| @ }; let q = r - m; unit } else { unit };"),
    ("the place of a ptr", "p: ptr<Node>, d: ref<read,LifetimeDomain>", "p, x",
     "let w = ref_from_ptr(write, p, d); store(w@payload, usize(0));", "let w = ref_from_ptr(write, p, d);",
     node("loan_read(d) { |x| @ }; "
          "let v = loan_read(d) { |x| let w = ref_from_ptr(read, p, x); usize(9) / read(w@payload) };")),
    ("a function of C", "a: ref<write,usize>", "z", "outside(a);", "", ONE),
    ("a number next to an owner", "a: ref<write,T>", "z", "store(a@used, usize(0));", "",
     table("loan_write(t) { |z| @ }; let q = { let w = t@used; usize(9) / w };")),
    ("an element of an owner", "a: ref<write,T>", "z",
     "if (usize(2) < len(array_span(a@data))) { store(element(array_span(a@data), usize(2)), usize(0)); } "
     "else { unit };", "",
     table("loan_write(t) { |z| if (usize(2) < len(array_span(z@data))) { "
           "store(element(array_span(z@data), usize(2)), usize(1)); @; "
           "let q = usize(9) / read(element(array_span(z@data), usize(2))); unit } else { unit } };")),
    ("a loan of a payload", "a: ref<write,V>", "z", "store(a, V::B);", "", ARM),
    ("a loan of a payload, put back", "a: ref<write,V>", "z", "let o = replace(a, V::B); store(a, o);", "", ARM),
    ("an exchanged array, its span", "a: ref<write,T>", "z", exchange("a@data"), "",
     table("loan_write(t) { |z| let s = array_span(z@data); @; let l = len(s); "
           "let v = if (usize(2) < l) { read(element(s, usize(2))) } else { usize(0) }; };")),
    ("an exchanged array, its length", "a: ref<write,T>", "z", exchange("a@data", 1), "",
     table("loan_write(t) { |z| if (usize(2) < len(array_span(z@data))) { @; "
           "let v = read(element(array_span(z@data), usize(2))); unit } else { unit } };")),
    ("an exchanged inner array", "a: ref<write,T2>", "z", "let w = a@t; " + exchange("w@data"), "",
     heap("let t = T2 { t: T { data: hb, used: usize(1) }, k: usize(1) }; loan_write(t) { |z| let o = z@t; "
          "let s = array_span(o@data); @; let l = len(s); "
          "let v = if (usize(2) < l) { read(element(s, usize(2))) } else { usize(0) }; }; "
          "let T2 { t: u, k } = t; let T { data, used } = u; release_heap(data); unit")),
]
# the name, the parameters, the result, the right body, the wrong body, the arguments, and the caller
READ = "let v = loan_read(g) { |z| read(element(array_span(z), r)) };"
NOT_ZERO = "if (usize(0) < m) { let r = @; let q = usize(9) / r; unit } else { unit };"
RELATIONS = [
    ("the argument", "x: usize", "usize", "x", "if (c) { x } else { n }", "m", NOT_ZERO),
    ("the argument, at one exit", "x: usize", "usize", "if (c) { return x; } else { unit }; x",
     "if (c) { return n; } else { unit }; x", "m", NOT_ZERO),
    ("at most the argument", "x: usize, y: usize", "usize", "if (x <= y) { x } else { y }",
     "if (x <= y) { x } else { x }", "m, usize(5)", "let r = @; let q = usize(5) - r;"),
    ("a range", "x: usize", "usize", "if (x < usize(4)) { x } else { usize(3) }",
     "if (x < usize(4)) { x } else { usize(4) }", "m", "let r = @; " + READ),
    ("not zero", "x: usize", "usize", "if (x == usize(0)) { usize(1) } else { x }",
     "if (x == usize(1)) { usize(1) } else { x }", "m", "let r = @; let q = usize(9) / r;"),
    ("a quotient", "x: usize", "usize", "x / usize(2)", "x", "m", "let r = @; let q = m - r; let w = r + usize(1);"),
    ("a remainder", "x: usize", "usize", "x % usize(4)", "x % usize(5)", "m", "let r = @; " + READ),
    ("an arm and its payload", "x: usize", "V", "if (x < usize(4)) { V::A(x) } else { V::B }",
     "if (x < usize(5)) { V::A(x) } else { V::B }", "m",
     "let r = match @ { A(k) => { k }, B => { usize(0) }, }; " + READ),
    ("an arm that never comes", "x: usize", "V", "V::A(x)", "if (c) { V::A(x) } else { V::B }", "m",
     "let w = match @ { A(k) => { usize(1) }, B => { usize(0) }, }; let q = usize(9) / w;"),
    ("another field", "x: usize", "P", "P { i: x % usize(4), j: n }", "P { i: n, j: x % usize(4) }", "m",
     "let r = @; let v = loan_read(g) { |z| read(element(array_span(z), r@i)) };"),
    ("the value before and after", "a: ref<write,usize>", "usize", "let o = read(a); o",
     "let o = read(a); store(a, usize(0)); o", "z",
     "let y = usize(1); loan_write(y) { |z| if (usize(0) < read(z)) { let r = @; "
     "if (usize(0) < r) { let q = usize(9) / read(z); unit } else { unit } } else { unit } };"),
    ("the value after", "a: ref<write,usize>", "usize", "store(a, n); read(a)", "let o = read(a); store(a, n); o", "z",
     "let y = m; loan_write(y) { |z| let r = @; if (usize(0) < r) { let q = usize(9) / read(z); unit } "
     "else { unit } };"),
    ("the written value", "a: ref<write,usize>, x: usize", "unit", "store(a, x); unit",
     "store(a, x); if (c) { store(a, n); unit } else { unit }", "z, usize(1)",
     "let y = m; loan_write(y) { |z| @; let q = usize(9) / read(z); unit };"),
    ("a step up", "a: ref<write,usize>", "unit",
     "let o = read(a); if (o < usize(9)) { store(a, o + usize(1)); unit } else { unit }",
     "let o = read(a); if (usize(0) < o) { store(a, o - usize(1)); unit } else { unit }", "z",
     "let y = usize(1); loan_write(y) { |z| @; let q = usize(9) / read(z); unit };"),
    ("two values together", "a: ref<write,usize>, b: ref<write,usize>", "unit",
     "if (c) { store(a, usize(1)); store(b, usize(1)); unit } else { store(a, usize(2)); store(b, usize(2)); unit }",
     "if (c) { store(a, usize(1)); store(b, usize(1)); unit } else { store(a, usize(2)); store(b, usize(0)); unit }",
     "z, y", "let u = usize(3); let w = usize(3); "
     "loan_write(u) { |z| loan_write(w) { |y| @; let q = usize(9) / read(y); unit } };"),
    ("the length of an array", "x: usize", "Option<HeapArray<usize>>", "try_heap_array<usize>(usize(4))",
     "try_heap_array<usize>(x)", "m",
     "match @ { None => { unit }, Some(hb) => { "
     "let v = loan_read(hb) { |z| read(element(array_span(z), usize(2))) }; release_heap(hb); unit }, };"),
]
# the name, the function, a right call, and a call that breaks a premise
TWO = "a: ref<write,usize>, b: ref<write,usize>" + MORE
FIVES = "let r = usize(5); let o = usize(5); "
APART = FIVES + "loan_write(r) { |z| loan_write(o) { |y| "
SAME = FIVES + "loan_write(r) { |z| "
FIVE = "let r = P { i: usize(5), j: usize(5) }; "
SUM = "let r = V::A(usize(1)); "
IN_ARM = SUM + "loan_write(r) { |z| match z { A(k) => { let q = h(z, k, c, n); unit }, B => { unit }, } };"
BESIDE = SUM + "let o = usize(1); loan_write(r) { |z| loan_read(o) { |y| let q = h(z, y, c, n); } };"
READS = (f"fn h(p: ptr<Node>, d: ref<read,LifetimeDomain>{MORE}) -> usize "
         "{ let w = ref_from_ptr(read, p, d); read(w@payload) }")
PREMISES = [
    ("apart, a division", f"fn h({TWO}) -> usize {{ store(a, usize(1)); store(b, usize(0)); usize(9) / read(a) }}",
     APART + "let q = h(z, y, c, n); } };", SAME + "let q = h(z, z, c, n); };"),
    ("apart, a later value", f"fn h({TWO}) -> unit {{ store(a, usize(1)); store(b, usize(0)); unit }}",
     APART + "h(z, y, c, n); } }; let q = usize(9) / r;", SAME + "h(z, z, c, n); }; let q = usize(9) / r;"),
    ("apart, the result", f"fn h({TWO}) -> usize {{ store(a, usize(1)); store(b, usize(0)); read(a) }}",
     APART + "let v = h(z, y, c, n); let q = usize(9) / v; } };",
     SAME + "let v = h(z, z, c, n); let q = usize(9) / v; };"),
    ("a whole and its field", f"fn h(a: ref<write,P>, b: ref<write,usize>{MORE}) -> usize "
     "{ store(a@i, usize(1)); store(b, usize(0)); usize(9) / read(a@i) }",
     FIVE + "let o = usize(5); loan_write(r) { |z| loan_write(o) { |y| let q = h(z, y, c, n); } };",
     FIVE + "loan_write(r) { |z| let q = h(z, z@i, c, n); };"),
    ("one element", f"fn h({TWO}) -> usize {{ store(a, usize(1)); store(b, usize(0)); usize(9) / read(a) }}",
     ARRAY + "loan_write(g) { |z| "
     "let q = h(element(array_span(z), usize(1)), element(array_span(z), usize(2)), c, n); };",
     ARRAY + "loan_write(g) { |z| "
     "let q = h(element(array_span(z), usize(1)), element(array_span(z), n % usize(4)), c, n); };"),
    ("a span and its element", f"fn h(a: ref<write,usize>, s: span<write,usize>{MORE}) -> usize {{ store(a, usize(1)); "
     "if (usize(1) < len(s)) { store(element(s, usize(1)), usize(0)); unit } else { unit }; usize(9) / read(a) }",
     ARRAY + "let o = usize(1); loan_write(g) { |z| loan_write(o) { |y| let q = h(y, array_span(z), c, n); } };",
     ARRAY + "loan_write(g) { |z| let q = h(element(array_span(z), usize(1)), array_span(z), c, n); };"),
    ("a sum and its payload",
     f"fn h(a: ref<write,V>, b: ref<read,usize>{MORE}) -> usize {{ store(a, V::B); read(b) }}", BESIDE, IN_ARM),
    ("a sum and its payload, through one more",
     f"fn h0(a: ref<write,V>, b: ref<read,usize>{MORE}) -> usize {{ store(a, V::B); read(b) }}\n"
     f"fn h(a: ref<write,V>, b: ref<read,usize>{MORE}) -> usize {{ h0(a, b, c, n) }}", BESIDE, IN_ARM),
    ("an exchanged array and its span", f"fn h(a: ref<write,T>, s: span<read,usize>{MORE}) -> usize "
     f"{{ {exchange('a@data')} if (usize(0) < len(s)) {{ read(element(s, usize(0))) % usize(2) }} "
     "else { usize(0) } }",
     ARRAY + table("loan_write(t) { |z| loan_read(g) { |y| let q = h(z, array_span(y), c, n); } };"),
     table("loan_write(t) { |z| let q = h(z, array_span(z@data), c, n); };")),
    ("a loan of an open function", f"fn h(a: ref<write,T>{MORE}) -> unit {{ {exchange('a@data')} unit }}\n"
     f"fn mid(a: ref<write,T>{MORE}) -> unit {{ h(a, c, n) }}",
     table("loan_write(t) { |z| { let s = array_span(z@data); let l = len(s); }; mid(z, c, n); };"),
     table("loan_write(t) { |z| let s = array_span(z@data); mid(z, c, n); "
           "let l = if (usize(0) < len(s)) { read(element(s, usize(0))) } else { usize(0) }; };")),
    ("a dead ptr", READS, node("let v = loan_read(d) { |x| h(p, x, c, n) };"),
     node("", "let v = loan_read(d) { |x| h(p, x, c, n) }; ")),
    ("another domain", READS,
     node("let e = lifetime_domain(); let v = loan_read(d) { |x| h(p, x, c, n) }; finalize_domain(e);"),
     node("let e = lifetime_domain(); let v = loan_read(e) { |x| h(p, x, c, n) }; finalize_domain(e);")),
]


def names(parameters):
    return ", ".join(re.findall(r"(?:^|, )(\w+): ", parameters))


def effect_ways(parameters, effect):
    """The function `h` that has the effect, or that reaches it, in nine ways."""
    given = names(parameters)

    def fn(name, body):
        return f"fn {name}({parameters}{MORE}) -> unit {{ {body} }}\n"

    direct = fn("h", effect + " unit")
    yield direct, 1
    yield fn("h", f"if (c) {{ {effect} unit }} else {{ unit }}; unit"), 1
    yield fn("h", f"if (c) {{ {effect} return unit; }} else {{ unit }}; unit"), 1
    yield fn("h", "loop (i = usize(0)) { if (i >= n) { break unit; } else { unit }; "
             f"{effect} continue(i + usize(1)); }}; unit"), 1
    inner = fn("h0", effect + " unit")
    yield inner + fn("h", f"h0({given}{GIVEN}); unit"), 1
    yield (inner + fn("h1", "unit")
           + fn("h", f"if (c) {{ h1({given}{GIVEN}) }} else {{ h0({given}{GIVEN}) }}; unit")), 1
    again = f"({given}, c, n - usize(1))"
    yield fn("h", f"if (n == usize(0)) {{ {effect} unit }} else {{ h{again} }}"), 1
    yield (fn("h", f"if (n == usize(0)) {{ unit }} else {{ h2{again} }}")
           + fn("h2", f"{effect} if (n == usize(0)) {{ unit }} else {{ h{again} }}")), 1
    yield direct, 2


def relation_ways(parameters, result, body):
    given = names(parameters)

    def fn(name, body):
        return f"fn {name}({parameters}{MORE}) -> {result} {{ {body} }}\n"

    direct = fn("h", body)
    yield direct, 1
    yield fn("h0", body) + fn("h", f"h0({given}{GIVEN})"), 1
    yield (fn("h0", body)
           + fn("h", f"if (n == usize(7)) {{ return h0({given}{GIVEN}); }} else {{ unit }}; h0({given}{GIVEN})")), 1
    yield fn("h", f"if (n == usize(7)) {{ {body} }} else {{ if (n == usize(0)) {{ {body} }} "
             f"else {{ h({given}, c, n - usize(1)) }} }}"), 1
    yield direct, 2


def called(function, arguments, caller, times):
    use = "{ " + CALL.sub(lambda _: f"h({arguments}{GIVEN})", caller) + " unit };"
    return (f"{TYPES}{function}fn f(c: bool, n: usize, m: usize) -> unit "
            f"{{ {use} {use if times == 2 else ''} unit }}\n{MAIN}")


def through_one_more(function):
    parameters, result = re.findall(r"fn h\((.*?)\) -> (\S+) \{", function)[-1]
    inner = re.sub(r"\bh\(", "h9(", function)
    return f"{inner}\nfn h({parameters}) -> {result} {{ h9({names(parameters)}) }}"


def premise_ways(function, right, use):
    for text, uses in ((function, [use]), (through_one_more(function), [use]), (function, [right, use]),
                       (function, [use, right])):
        body = " ".join("{ " + u + " unit };" for u in uses)
        yield f"{TYPES}{text}\nfn f(c: bool, n: usize, m: usize) -> unit {{ {body} unit }}\n{MAIN}"


def cases():
    """The kind, the name, the program to refuse and the safe one."""
    for name, parameters, arguments, effect, without, caller in EFFECTS:
        caller = (ARRAY if "g;" in caller else "") + caller
        pair = [[called(h, arguments, caller, times) for h, times in effect_ways(parameters, e)]
                for e in (effect, without)]
        yield from (("effect", f"{name}, way {i}", *p) for i, p in enumerate(zip(*pair, strict=True)))
    for name, parameters, result, right, wrong, arguments, caller in RELATIONS:
        caller = (ARRAY if "read(g)" in caller else "") + caller
        pair = [[called(h, arguments, caller, times) for h, times in relation_ways(parameters, result, b)]
                for b in (wrong, right)]
        yield from (("relation", f"{name}, way {i}", *p) for i, p in enumerate(zip(*pair, strict=True)))
    for name, function, right, wrong in PREMISES:
        pair = [premise_ways(function, right, use) for use in (wrong, right)]
        yield from (("premise", f"{name}, way {i}", *p) for i, p in enumerate(zip(*pair, strict=True)))
    # Where `c` holds the result is `n`, and else `m`. Only the first exit has a relation to `n`.
    exits = ("fn h(n: usize, m: usize) -> usize {{ if (n < m) {{ n }} else {{ m }} }}\n"
             "fn f(n: usize, m: usize, c: bool) -> usize {{ if (c) {{ return n; }} else {{ unit }}; h({0}, {0}) }}\n"
             "export(c) fn go(n: usize, m: usize, c: bool) -> usize {{ n - f(n, m, c) }}\n")
    yield "relation", "of one exit, beside a call", exits.format("m"), exits.format("n")


# That the number of pieces is not above the position is not written, and the plain search does not find it.
PIECES = ("let pieces = loop (at = usize(0), k = usize(0)) { let t = next(n, at); "
          "if (t < n) { continue(t + usize(1), k + usize(1)); } else { break k; } }; ")
NEXT = ("fn next(n: usize, from: usize) -> usize { loop (i = from) { "
        "if (i < n && i % usize(3) != usize(0)) { continue(i + usize(1)); } else { break i; } } }\n")


def with_pieces(text):
    return NEXT + re.sub(r"(?m)^fn h\(.*?\) -> \S+ \{ ", lambda head: head[0] + PIECES, text)


def told_wide(path):
    """The calls that go by a summary of the wide search. The bodies have to give what it promises."""
    ran = subprocess.run([newlangc, "--audit-summaries", path], capture_output=True, text=True)
    total = json.loads(ran.stdout.splitlines()[-1])
    return 0 if total["wrong"] or total["denied"] else total["told_wide"]


def main():
    # What the compiler proved when this was written. More is fine.
    least = {"effect": 153, "relation": 63, "premise": 48}
    everything = list(cases())
    wide = sys.argv[2:] == ["wide"]
    if wide:
        least = {"effect": 21, "relation": 15, "premise": 10}
        everything = [(kind, name, *map(with_pieces, pair)) for kind, name, *pair in everything if "way 0" in name]
    with TemporaryDirectory() as folder, ThreadPoolExecutor(2) as workers:
        def answer(job):
            number, text = job
            path = Path(folder) / f"{number}.nl"
            path.write_text(text)
            ran = subprocess.run([newlangc, "--check", path], capture_output=True, text=True)
            return ran, not wide or ran.returncode != 0 or told_wide(path)

        answers = list(workers.map(answer, enumerate(text for case in everything for text in case[2:])))
    faults, shown = [], Counter()
    for (kind, name, refuse, _), (wrong, _), (right, new) in zip(everything, answers[::2], answers[1::2], strict=True):
        if wrong.returncode != 3:
            faults.append(f"{kind}: {name}: exit {wrong.returncode}, and not refused\n{refuse}{wrong.stderr}")
        if right.returncode not in (0, 3):
            faults.append(f"{kind}: {name}: exit {right.returncode} for the safe one\n{right.stderr}")
        shown[kind] += wrong.returncode == 3 and right.returncode == 0 and bool(new)
    faults += [f"{kind}: {shown[kind]} pairs show something, and {n} did"
               for kind, n in least.items() if shown[kind] < n]
    print("\n".join(faults) or f"{len(everything)} pairs, of which the safe one is accepted: {dict(shown)}")
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())
