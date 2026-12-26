"""Fields of a field, two and three levels down.

Each operation runs in place and through a function, from the loan of a local
product and from an element. `STALE` writes a field that a proof still uses, by
each way to it or to a product around it.
"""

DECLARATIONS = """struct R { m: u8, n: u16 }
struct Q { x: u8, r: R, z: u8 }
struct P { a: u8, q: Q, b: u8 }
fn made() -> P {
    P { a: u8(1), q: Q { x: u8(2), r: R { m: u8(4), n: u16(600) }, z: u8(3) }, b: u8(5) }
}
fn put(r: ref<write,u8>, v: u8) -> u8 { let o = read(r); store(r, v); o }
fn get(q: ref<read,Q>) -> u8 { let r = q@r; read(r@m) }
fn inner(q: ref<write,Q>, v: u8) -> u8 { let r = q@r; let o = read(r@m); store(r@m, v); o }
fn outer(p: ref<write,P>, v: u8) -> u8 { inner(p@q, v) }
fn check(p: ref<read,P>, x: u8, m: u8, n: u16) -> unit {
    let q = p@q; let r = q@r;
    let vx = read(q@x); let vm = read(r@m); let vn = read(r@n);
    let va = read(p@a); let vz = read(q@z); let vb = read(p@b);
    assert(vx == x); assert(vm == m); assert(vn == n);
    assert(va == u8(1)); assert(vz == u8(3)); assert(vb == u8(5))
}
"""
SECOND, THIRD = "let q = p@q; ", "let q = p@q; let r = q@r; "
# name: what is done with p, its result o, then x, m and n
OPERATIONS = {
    "read": (THIRD + "let u = read(r@n); assert(u == u16(600)); let o = read(q@x)", 2, (2, 4, 600)),
    "store": (THIRD + "store(q@x, u8(8)); store(r@m, u8(9)); let o = read(r@m)", 9, (8, 9, 600)),
    "replace": (THIRD + "let u = replace(q@x, u8(8)); assert(u == u8(2)); let o = replace(r@m, u8(9))", 4, (8, 9, 600)),
    "product": (SECOND + "store(q@r, R { m: u8(7), n: u16(1) }); let k = read(q@r); let o = k@m", 7, (2, 7, 1)),
    "replace-product": (SECOND + "let k = replace(q@r, R { m: u8(7), n: u16(1) }); let o = k@m", 4, (2, 7, 1)),
    "swap": (THIRD + "swap(q@x, r@m); let o = read(q@x)", 4, (4, 2, 600)),
    "call-scalar": (THIRD + "let u = put(q@x, u8(8)); let o = put(r@m, u8(9))", 4, (8, 9, 600)),
    "call-product": (SECOND + "let u = inner(q, u8(9)); let o = get(q)", 9, (2, 9, 600)),
    "call-field": ("let o = inner(p@q, u8(9))", 4, (2, 9, 600)),
    "call-nested": ("let o = outer(p, u8(9))", 4, (2, 9, 600)),
    "arm": (THIRD + "if (read(q@z) == u8(3)) { store(r@m, u8(9)) } else { store(q@x, u8(1)) }; "
            "let o = read(r@m)", 9, (2, 9, 600)),
    "loop": (THIRD + "let d = loop (n = u8(0)) { if (n < u8(3)) { store(r@m, n); continue(n + u8(1)); } "
             "else { break unit; } }; let o = read(r@m)", 2, (2, 2, 600)),
}
PLACES = ("local", "local-call", "element", "element-call", "span", "heap")
CELLS = [(name, place) for name in OPERATIONS for place in PLACES]


def program(name, place):
    body, result, (x, m, n) = OPERATIONS[name]
    functions = f"fn act(p: ref<write,P>) -> u8 {{ {body}; o }}\n"
    check = f"check(%s, u8({x}), u8({m}), u16({n}))"
    if place.startswith("local"):
        take = "let v = made();"
        use = "act(p)" if place.endswith("call") else body + "; o"
        look = f"loan_read(v) {{ |p| {check % 'p'} }};"
        end = "unit"
    else:
        take = "let v = Array<P,3>{made(), made(), made()};"
        end = "unit"
        if place == "heap":
            take = ("let v = match try_heap_array<P>(usize(3)) { None => { return unit; }, Some(h) => { h }, };\n"
                    "    loan_write(v) { |p| let t = array_span(p); store(element(t, usize(0)), made()); "
                    "store(element(t, usize(1)), made()); store(element(t, usize(2)), made()) };")
            end = "release_heap(v)"
        use = "act(element(t, i))" if place.endswith("call") else f"let p = element(t, i); {body}; o"
        use = f"if (i < len(t)) {{ {use} }} else {{ u8(0) }}"
        if place == "span":
            functions += f"fn some(t: span<write,P>, i: usize) -> u8 {{ {use} }}\n"
            use = "some(t, i)"
        use = "let t = array_span(p); " + use
        look = ("loan_read(v) { |p| let t = array_span(p); if (usize(3) == len(t)) { "
                "check(element(t, usize(0)), u8(2), u8(4), u16(600)); "
                + check % "element(t, usize(1))" + "; check(element(t, usize(2)), u8(2), u8(4), u16(600)) "
                "} else { assert(usize(1) == usize(0)) } };")
    return (DECLARATIONS + functions + f"fn go(i: usize) -> unit {{\n    {take}\n"
            f"    let o = loan_write(v) {{ |p| {use} }};\n    {look}\n    assert(o == u8({result}));\n"
            f"    {end}\n}}\nfn main() -> unit {{ go(usize(1)) }}\n")


WRITES = {
    "field": "store(r@m, u8(9))",
    "product": "store(q@r, R { m: u8(9), n: u16(1) })",
    "replace": "let k = replace(q@r, R { m: u8(9), n: u16(1) })",
    "outer": "store(q, Q { x: u8(1), r: R { m: u8(9), n: u16(1) }, z: u8(1) })",
    "whole": "store(p, P { a: u8(1), q: Q { x: u8(1), r: R { m: u8(9), n: u16(1) }, z: u8(1) }, b: u8(1) })",
    "call-scalar": "let k = put(r@m, u8(9))",
    "call-product": "let k = inner(q, u8(9))",
    "call-field": "let k = inner(p@q, u8(9))",
    "call-whole": "let k = outer(p, u8(9))",
    "arm": "if (read(q@x) == u8(3)) { let k = outer(p, u8(9)); unit } else { unit }",
}
SOURCES = {
    "local": "fn go(i: usize) -> unit { let v = made(); loan_write(v) { |p| %s } }",
    "formal": "fn go(p: ref<write,P>) -> unit { %s }",
    "element": ("fn go(i: usize) -> unit { let v = Array<P,3>{made(), made(), made()}; loan_write(v) { |w| "
                "let t = array_span(w); let p = element(t, usize(1)); %s } }"),
}


def stale():
    """Wrong and right programs. The write leaves 9 or 3 in the index."""
    for write, text in WRITES.items():
        for source, form in SOURCES.items():
            body = (THIRD + f"store(r@m, u8(1)); {text}; let v = read(r@m); "
                    "let y = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)}; "
                    "let h = loan_read(y) { |s| read(element(array_span(s), usize(v))) }; unit")
            wrong = DECLARATIONS + form % body + "\nfn main() -> unit { unit }\n"
            yield f"nested-{write}-{source}", wrong, wrong.replace("u8(9)", "u8(3)"), "SPAN-ELEMENT-BOUNDS"
