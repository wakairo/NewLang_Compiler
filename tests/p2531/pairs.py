"""Pairs of a program that CHECK refuses and a near one that it accepts (section 31.2)."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

DECLARED = """extern(c) type List;
extern(c, struct other) type Other;
unchecked extern(c) fn put(l: ref<write,List>, text: span<read,u8>) -> i32;
unchecked extern(c) fn flag(l: ref<read,List>) -> bool;
unchecked extern(c) fn two(a: ref<write,List>, b: ref<read,List>) -> unit;
unchecked extern(c) fn mixed(a: ref<write,List>, b: ref<write,Other>) -> unit;
unchecked extern(c) fn same(a: ref<read,List>, b: ref<read,List>) -> bool;
unchecked extern(c) fn fill(a: ref<write,Array<u8,4>>) -> unit;
unchecked extern(c) fn look(a: ref<read,Array<u8,4>>) -> unit;
unchecked extern(c) fn wspan(d: span<write,u8>) -> unit;
unchecked extern(c) fn wrote(d: span<write,u8>) -> usize;
unchecked extern(c) fn rspan(d: span<read,u8>) -> unit;
unchecked extern(c) fn wopt(d: Option<span<write,u8>>) -> unit;
unchecked extern(c) fn mv(d: span<write,u8>, s: span<read,u8>) -> unit;
unchecked extern(c) fn rr(d: span<read,u8>, s: span<read,u8>) -> unit;
unchecked extern(c) fn mopt(d: span<read,u8>, s: Option<span<write,u8>>) -> unit;
unchecked extern(c) fn one(x: ref<write,u8>, y: ref<read,u8>) -> unit;
unchecked extern(c) fn w1(x: ref<write,u8>) -> unit;
unchecked extern(c) fn r1(x: ref<read,u8>) -> unit;
unchecked extern(c) fn num() -> usize;
unchecked extern(c) fn yes(v: u8) -> bool;
"""
UNIT = "fn f() -> unit { unit }\n"


def f(body, head="l: ref<write,List>, m: ref<read,List>", result="unit"):
    return f"{DECLARED}fn f({head}) -> {result} {{ {body} }}\n"


def m(body, more="", loan="loan_write"):
    return (f"{DECLARED}{more}fn main() -> unit {{ let a = Array<u8,4>{{u8(1), u8(2), u8(3), u8(0)}};\n"
            f"{loan}(a) {{ |r| let s = array_span(r); {body} }}; }}\n")


def d(text):
    return DECLARED + text + "\n"


def use(i):
    """Only the known value of element i proves this."""
    return f"let k = usize(read(element(s, usize({i})))); let v = read(element(s, k)); "


def part(start, count):
    return f"subspan(s, usize({start}), usize({count}))"


def local(text):
    return (f"{DECLARED}fn main() -> unit {{ let x = u8(1); loan_write(x) {{ |r| {text}(r); }}; "
            "let a = Array<u8,2>{u8(1), u8(2)}; "
            "loan_read(a) { |q| let v = read(element(array_span(q), usize(x))); }; }\n")


POSITION, USE = "EXTERN-TYPE-POSITION", "EXTERN-TYPE-USE"
OVERLAP, NAME = "EXTERN-OVERLAP", "EXTERN-NAME"
FLAG = f("let x = flag(m); unit")
G = d("unchecked extern(c) fn g() -> unit;")
SPAN = "SPAN-ELEMENT-BOUNDS"

OWNER = """struct Unsent { data: HeapArray<u8>, code: i32 }
sum Sent { Done(u32), Refused(Unsent), }
"""


def owner(text):
    """Text is what follows when C has the elements of an owner that a sum carried."""
    return (f"{DECLARED}{OWNER}fn f(s: Sent) -> Sent {{ match s {{ Done(n) => {{ Sent::Done(n) }}, "
            f"Refused(u) => {{ let Unsent {{ data, code }} = u; {text} }}, }} }}\n")


LEND = "loan_write(data) { |r| wspan(array_span(r)); };"
BACK = "Sent::Refused(Unsent { data: data, code: code })"

# The name, the accepted program, the refused one, and the code of the refusal.
PAIRS = [
    # What a source can do with a type of C.
    ("value parameter", f("unit", "l: ref<read,List>"), f("unit", "l: List"), POSITION),
    ("result", f("flag(l)", "l: ref<read,List>", "bool"),
     f("l", "l: ref<read,List>", "ref<read,List>"), POSITION),
    ("struct field", d(f"struct S {{ l: u8 }}\n{UNIT}"), d(f"struct S {{ l: List }}\n{UNIT}"), POSITION),
    ("ref in a field", d(f"struct S {{ l: u8 }}\n{UNIT}"),
     d(f"struct S {{ l: ref<read,List> }}\n{UNIT}"), POSITION),
    ("sum payload", d(f"sum S {{ A, B(u8) }}\n{UNIT}"), d(f"sum S {{ A, B(List) }}\n{UNIT}"), POSITION),
    ("Array element", f("unit", "a: ref<read,Array<u8,2>>"),
     f("unit", "a: ref<read,Array<List,2>>"), POSITION),
    ("span element", f("unit", "a: span<read,u8>"), f("unit", "a: span<read,List>"), POSITION),
    ("Option", f("unit", "a: Option<u8>"), f("unit", "a: Option<List>"), POSITION),
    ("heap array",
     f("match try_heap_array<u8>(usize(4)) { None => { unit }, Some(h) => { release_heap(h); unit }, }"),
     f("match try_heap_array<List>(usize(4)) { None => { unit }, Some(h) => { release_heap(h); unit }, }"),
     POSITION),
    ("ptr", f("unit", "a: ref<read,List>"), f("unit", "a: ptr<List>"), POSITION),
    ("link", d(f"struct S {{ n: Option<ptr<S>>, v: u16, w: u8 }}\n{UNIT}"),
     d(f"struct S {{ n: Option<ptr<List>>, v: u16, w: u8 }}\n{UNIT}"), "P3-UNKNOWN-TYPE"),
    ("exclusive ref", f("unit", "a: ref<read,List>"), f("unit", "a: ref<read,exclusive,List>"), None),
    ("read", FLAG, f("let x = read(m); unit"), USE),
    ("let", FLAG, f("let x = m; unit"), USE),
    ("block", FLAG, f("let x = flag({ m }); unit"), USE),
    ("choice", f("let x = if (yes(u8(1))) { flag(m) } else { flag(l) }; unit"),
     f("let x = flag(if (yes(u8(1))) { m } else { m }); unit"), USE),
    ("ptr_from_ref", FLAG, f("let x = ptr_from_ref(m); unit"), USE),
    ("swap", FLAG, f("swap(l, l); unit"), USE),
    ("replace", FLAG, f("let x = replace(l, u8(1)); unit"), None),
    ("store", FLAG, f("store(l, u8(1)); unit"), None),
    ("field", FLAG, f("let x = m@v; unit"), None),
    ("loan", FLAG, f("loan_read(m) { |q| let x = flag(q); unit }"), None),
    ("Some", FLAG, f("let x = Option<u8>::Some(m); unit"), None),
    ("weaken only", f("let x = flag(l); unit"),
     f("let x = put(m, t); unit", "m: ref<read,List>, t: span<read,u8>"), "P3-TYPE-MISMATCH"),
    ("two types", f("let x = flag(l); unit"), f("let x = flag(l); unit", "l: ref<read,Other>"),
     "P3-TYPE-MISMATCH"),
    # Declarations.
    ("unchecked", G, d("extern(c) fn g() -> unit;"), "EXTERN-UNCHECKED"),
    ("body", G, d("unchecked extern(c) fn g() -> unit { unit }"), "EXTERN-BODY"),
    ("generic", G, d("unchecked extern(c) fn g<T>() -> unit;"), None),
    ("language", G, d("unchecked extern(rust) fn g() -> unit;"), "EXTERN-LANGUAGE"),
    ("with export", G, d("export(c) unchecked extern(c) fn g() -> unit;"), None),
    ("nonnull mark", d("unchecked extern(c) fn g(a: ref<read,u8>) -> unit;"),
     d("unchecked extern(c) fn g(nonnull a: ref<read,u8>) -> unit;"), None),
    ("cstr mark", d("unchecked extern(c) fn g(a: span<read,u8>) -> unit;"),
     d("unchecked extern(c) fn g(cstr a: span<read,u8>) -> unit;"), None),
    ("Option value", d("unchecked extern(c) fn g(a: Option<span<read,u8>>) -> unit;"),
     d("unchecked extern(c) fn g(a: Option<u8>) -> unit;"), "EXTERN-PARAMETER"),
    ("struct argument", d("struct P { a: u8, b: u8 }\nunchecked extern(c) fn g(a: ref<read,u8>) -> unit;"),
     d("struct P { a: u8, b: u8 }\nunchecked extern(c) fn g(a: ref<read,P>) -> unit;"), "EXTERN-PARAMETER"),
    ("Option result", d("unchecked extern(c) fn g() -> u8;"),
     d("unchecked extern(c) fn g() -> Option<u8>;"), "EXTERN-RESULT"),
    ("same name", G, d("unchecked extern(c) fn num() -> unit;"), "P11-DUPLICATE-FUNCTION"),
    ("words are names",
     "fn extern(type: u8) -> u8 { let c = type; c }\nfn main() -> unit { let v = extern(u8(1)); }\n",
     "fn extern(type: u8) -> u8 { let c = type; d }\nfn main() -> unit { let v = extern(u8(1)); }\n", None),
    ("exported ref", d("export(c) fn e(nonnull l: ref<read,List>) -> bool { flag(l) }"),
     d("export(c) fn e(l: ref<read,List>) -> bool { flag(l) }"), "EXPORT-PARAMETER"),
    ("exported value", d("export(c) fn e(nonnull l: ref<read,List>) -> bool { flag(l) }"),
     d("export(c) fn e(l: List) -> bool { true }"), POSITION),
    # The name in C.
    ("keyword", d("unchecked extern(c, match) fn g() -> u8;"), d("unchecked extern(c) fn register() -> u8;"), NAME),
    ("keyword in C", d("unchecked extern(c, regist) fn register() -> u8;"),
     d("unchecked extern(c, register) fn g() -> u8;"), NAME),
    ("main", d("unchecked extern(c, mains) fn g() -> u8;"), d("unchecked extern(c, main) fn g() -> u8;"), NAME),
    ("reserved", d("unchecked extern(c, n_x) fn g() -> u8;"), d("unchecked extern(c, nl_x) fn g() -> u8;"), NAME),
    ("type keyword", d("extern(c) type FILE;"), d("extern(c) type long;"), NAME),
    ("type keyword in C", d("extern(c, struct longs) type T;"), d("extern(c, struct long) type T;"), NAME),
    ("struct names a type", d("extern(c, struct list) type T;"),
     d("unchecked extern(c, struct list) fn g() -> u8;"), None),
    ("one name", d("extern(c, union list) type T;"), d("extern(c, struct union list) type T;"), None),
    ("no expression", d("unchecked extern(c, list) fn g() -> u8;"),
     d("unchecked extern(c, list + 1) fn g() -> u8;"), None),
    ("no literal", d("unchecked extern(c, x1) fn g() -> u8;"), d("unchecked extern(c, 1) fn g() -> u8;"), NAME),
    ("export has one name", d("export(c) fn e() -> u8 { u8(1) }"),
     d("export(c, x) fn e() -> u8 { u8(1) }"), "EXPORT-DECLARATION"),
    # The library would call itself.
    ("own export", d("unchecked extern(c, e2) fn g() -> u8;\nexport(c) fn e() -> u8 { g() }"),
     d("unchecked extern(c, e) fn g() -> u8;\nexport(c) fn e() -> u8 { g() }"), NAME),
    ("later export", d("unchecked extern(c, z) fn g() -> u8;\nfn z() -> u8 { g() }"),
     d("unchecked extern(c, z) fn g() -> u8;\nexport(c) fn z() -> u8 { g() }"), NAME),
    # A name in C hides nothing.
    ("built-in read",
     d("unchecked extern(c, read) fn c_read(n: i32, to: span<write,u8>) -> i64;\n"
       "fn f(r: ref<read,u8>) -> u8 { read(r) }"),
     d("unchecked extern(c) fn read(n: i32, to: span<write,u8>) -> i64;\n"
       "fn f(r: ref<read,u8>) -> u8 { read(r) }"), "P3-ARITY"),
    ("one function twice",
     d("unchecked extern(c, g) fn g1(a: u8) -> u8;\nunchecked extern(c, g) fn g2(a: i8) -> u8;"),
     d("unchecked extern(c, g) fn g1(a: u8) -> u8;\nunchecked extern(c, h) fn g1(a: i8) -> u8;"),
     "P11-DUPLICATE-FUNCTION"),
    # Every value can be the result.
    ("range of a result", m("let n = num(); if (n < usize(4)) { let v = read(element(s, n)); unit } else { unit }"),
     m("let n = num(); let v = read(element(s, n)); unit"), SPAN),
    ("two equal calls",
     m("let n = num(); if (n < usize(4)) { let k = n; let v = read(element(s, k)); unit } else { unit }"),
     m("let n = num(); if (n < usize(4)) { let k = num(); let v = read(element(s, k)); unit } else { unit }"),
     SPAN),
    ("equal calls, one argument",
     m("let y = yes(u8(1)); let k = if (y) { usize(3) } else { usize(9) }; "
       "if (y) { let v = read(element(s, usize(3))); } else { };"),
     m("let k = if (yes(u8(1))) { usize(3) } else { usize(9) }; "
       "if (yes(u8(1))) { let v = read(element(s, k)); } else { };"), SPAN),
    ("a result counts nothing", m(f"let n = wrote({part(1, 3)}); if (n == usize(3)) {{ {use(0)} }} else {{ }};"),
     m(f"let n = wrote(s); if (n == usize(3)) {{ {use(0)} }} else {{ }};"), SPAN),
    ("assert", m("let n = num(); assert(n == usize(3));"), m("assert(num() == usize(3));"),
     "ASSERT-CONDITION-PROFILE"),
    # C can have changed what it receives to write, and nothing else.
    ("write or read an Array", m(f"look(r); {use(0)}"), m(f"fill(r); {use(0)}"), SPAN),
    ("before a write", m(f"{use(0)}fill(r);"), m(f"fill(r); {use(0)}"), SPAN),
    ("write or read a span", m(f"rspan(s); {use(0)}"), m(f"wspan(s); {use(0)}"), SPAN),
    ("another part", m(f"wspan({part(1, 3)}); {use(0)}"), m(f"wspan({part(0, 3)}); {use(0)}"), SPAN),
    ("read parameter for a write span", m(f"mv({part(2, 2)}, {part(0, 2)}); {use(0)}"),
     m(f"mv({part(0, 2)}, {part(2, 2)}); {use(0)}"), SPAN),
    ("write an Option", m(f"wopt(Option<span<write,u8>>::None); {use(0)}"),
     m(f"wopt(Option<span<write,u8>>::Some(s)); {use(0)}"), SPAN),
    ("write a ref", m(f"w1(element(s, usize(1))); {use(0)}"), m(f"w1(element(s, usize(0))); {use(0)}"), SPAN),
    ("write an element that a run selects",
     m(f"let i = num(); if (i < usize(2)) {{ w1(element(s, i)); {use(2)} }} else {{ }};"),
     m(f"let i = num(); if (i < usize(2)) {{ w1(element(s, i)); {use(1)} }} else {{ }};"), SPAN),
    ("write or read a local", local("r1"), local("w1"), SPAN),
    ("a read loan", m(f"look(r); {use(0)}", loan="loan_read"), m(f"fill(r); {use(0)}", loan="loan_read"), None),
    ("another binding", m(f"let t = {part(0, 2)}; let u = {part(0, 3)}; rspan(u); "
       "let k = usize(read(element(t, usize(0)))); let v = read(element(t, k));"),
     m(f"let t = {part(0, 2)}; let u = {part(0, 3)}; wspan(u); "
       "let k = usize(read(element(t, usize(0)))); let v = read(element(t, k));"), SPAN),
    ("earlier value",
     m("let k = usize(read(element(s, usize(0)))); wspan(s); let v = read(element(s, k));"),
     m("wspan(s); let k = usize(read(element(s, usize(0)))); let v = read(element(s, k));"), SPAN),
    ("in a helper", m(f"h(r); {use(0)}", "fn h(a: ref<write,Array<u8,4>>) -> unit { look(a) }\n"),
     m(f"h(r); {use(0)}", "fn h(a: ref<write,Array<u8,4>>) -> unit { fill(a) }\n"), SPAN),
    ("in a loop",
     m(f"loop (i = usize(0)) {{ {use(0)} look(r); if (i < usize(3)) {{ continue(i + usize(1)); }} else {{ break unit; }} }};"),
     m(f"loop (i = usize(0)) {{ {use(0)} fill(r); if (i < usize(3)) {{ continue(i + usize(1)); }} else {{ break unit; }} }};"),
     SPAN),
    ("in one arm", m(f"if (yes(u8(1))) {{ look(r); unit }} else {{ unit }}; {use(0)}"),
     m(f"if (yes(u8(1))) {{ fill(r); unit }} else {{ unit }}; {use(0)}"), SPAN),
    ("the length stays", m("wspan(s); let n = len(s); let v = read(element(s, n - usize(1)));"),
     m("wspan(s); let n = len(s); let v = read(element(s, n));"), SPAN),
    # An owner that a sum carries (section 26.26a), lent to C.
    ("released during the loan", owner(f"{LEND} release_heap(data); Sent::Done(u32(1))"),
     owner("loan_write(data) { |r| wspan(array_span(r)); release_heap(data); }; Sent::Done(u32(1))"), None),
    ("carried during the loan", owner(f"{LEND} {BACK}"),
     owner(f"loan_write(data) {{ |r| let t = {BACK}; wspan(array_span(r)); t }}"), None),
    ("not released", owner(f"{LEND} release_heap(data); Sent::Done(u32(1))"),
     owner(f"{LEND} Sent::Done(u32(1))"), None),
    ("used after it is carried", owner(f"{LEND} {BACK}"), owner(f"let t = {BACK}; {LEND} t"), None),
    ("released and carried", owner(f"{LEND} {BACK}"), owner(f"{LEND} release_heap(data); {BACK}"), None),
    ("the owner to C", owner(f"{LEND} {BACK}"), owner(f"wspan(data); {BACK}"), "P3-TYPE-MISMATCH"),
    ("the sum to C", d(OWNER + "unchecked extern(c) fn g(a: Option<span<read,u8>>) -> unit;"),
     d(OWNER + "unchecked extern(c) fn g(a: Sent) -> unit;"), "EXTERN-PARAMETER"),
    # An overlap that every run has.
    ("spans", m(f"mv({part(0, 2)}, {part(2, 2)});"), m(f"mv({part(0, 2)}, {part(1, 2)});"), OVERLAP),
    ("read spans", m(f"rr({part(0, 2)}, {part(1, 2)});"), m(f"mv({part(0, 2)}, {part(1, 2)});"), OVERLAP),
    ("empty span", m(f"mv({part(0, 2)}, {part(1, 0)});"), m(f"mv({part(0, 2)}, {part(1, 1)});"), OVERLAP),
    ("Some span", m(f"mopt({part(0, 2)}, Option<span<write,u8>>::None);"),
     m(f"mopt({part(0, 2)}, Option<span<write,u8>>::Some({part(1, 2)}));"), OVERLAP),
    ("refs", m("one(element(s, usize(0)), element(s, usize(1)));"),
     m("one(element(s, usize(0)), element(s, usize(0)));"), OVERLAP),
    ("unknown spans", f("mv(a, b)", "a: span<write,u8>, b: span<read,u8>"), m("mv(s, s);"), OVERLAP),
    ("one object of C", f("two(l, m)"), f("two(l, l)"), OVERLAP),
    ("one object of C, only read", f("let x = same(l, l); unit"), f("two(l, l); unit"), OVERLAP),
    ("one object of C, through a function",
     d("fn h(a: ref<write,List>, b: ref<read,List>) -> unit { two(a, b) }\n"
       "fn f(l: ref<write,List>, m: ref<read,List>) -> unit { h(l, m) }"),
     d("fn h(a: ref<write,List>, b: ref<read,List>) -> unit { two(a, b) }\n"
       "fn f(l: ref<write,List>, m: ref<read,List>) -> unit { h(l, l) }"), OVERLAP),
]


def check(compiler, source, text):
    source.write_text(text)
    result = subprocess.run([compiler, "--check", str(source)], capture_output=True, text=True, timeout=60)
    return result.returncode, result.stderr


def main(compiler):
    wrong = []
    with TemporaryDirectory(prefix="p2531-") as temporary:
        source = Path(temporary) / "pair.nl"
        for name, accepted, refused, code in PAIRS:
            good, bad = check(compiler, source, accepted), check(compiler, source, refused)
            if "-v" in sys.argv:
                print(name, bad[1], end="")
            if good != (0, "") or bad[0] != 3 or f"[{code or ''}" not in bad[1] or "INTERNAL" in bad[1]:
                wrong.append((name, good, bad))
    for line in wrong:
        print(*line, file=sys.stderr)
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
