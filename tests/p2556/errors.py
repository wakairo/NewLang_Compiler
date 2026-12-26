"""What a write to one element must make unknown, each beside a right program.

`probe` needs a number below 4. The right program differs from the wrong one in
one text. Nothing calls `go`, so its indices are unknown.
"""

ELEMENT, POINTER = "SPAN-ELEMENT-BOUNDS", "SPAN-POINTER-DEFERRED"
DECLARATIONS = """struct Tok { kind: u32, other: u32 }
fn tok(n: u32) -> Tok { Tok { kind: n, other: n } }
fn put(r: ref<write,u32>, v: u32) -> unit { store(r, v) }
fn get(r: ref<read,u32>) -> u32 { read(r) }
unchecked extern(c) fn fill(r: ref<write,u32>) -> unit;
"""


def probe(v):
    return ("let z = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)}; "
            f"let q = loan_read(z) {{ |r| read(element(array_span(r), usize({v}))) }}; unit")


TWO = "let c = element(t, usize(1)); store(c@kind, u32(1)); store(c@other, u32(1)); let e = element(t, i); "
READ = "let v = read(c@kind); " + probe("v")
KIND = ("e@kind", "e@other")
W2 = "fn f(a: ref<write,Tok>, b: ref<write,Tok>) -> unit "
BOTH = "f(element(t, i), element(t, j))"
LOOP = "let d = loop (n = u32(0)) { if (n < u32(3)) { %s; continue(n + u32(1)); } else { break unit; } }; "


def stale(between, read="read(b@kind)"):
    return f"{{ store(b@kind, u32(1)); {between} let v = {read}; {probe('v')} }}"


# In the function that has the elements. A constant index names one of them in a
# local Array only: other places keep no value of an element.
HERE = {
    "store": ("", TWO + "store(e@kind, u32(9)); " + READ, KIND),
    "replace": ("", TWO + "let o = replace(e@kind, u32(9)); " + READ, KIND),
    "whole": ("", TWO + "store(e, tok(u32(9))); " + READ, ("store(e, tok(u32(9)))", "let o = read(e)")),
    "call-field": ("", TWO + "put(e@kind, u32(9)); " + READ, KIND),
    "call-element": ("fn f(a: ref<write,Tok>) -> unit { store(a@kind, u32(9)) }", TWO + "f(e); " + READ,
                     ("store(a@kind, u32(9))", "let o = read(a@kind); unit")),
    "call-nested": ("fn g(a: ref<write,Tok>) -> unit { put(a@kind, u32(9)) }\n"
                    "fn f(a: ref<write,Tok>) -> unit { g(a) }", TWO + "f(e); " + READ,
                    ("f(e);", "f(e); store(c@kind, u32(2));")),
    "loop": ("", TWO + LOOP % "store(e@kind, u32(9))" + READ, KIND),
    "call-loop": ("", TWO + LOOP % "put(e@kind, u32(9))" + READ, KIND),
    "arm": ("", TWO + "if (i == usize(2)) { store(e@kind, u32(9)) } else { unit }; " + READ, KIND),
    "call-arm": ("", TWO + "if (i == usize(2)) { put(e@kind, u32(9)) } else { unit }; " + READ, KIND),
    "call-c": ("", TWO + "fill(e@kind); " + READ, KIND),
}
# In a function that gets two ways to one element.
THERE = {
    "two": (W2 + stale("store(a@kind, u32(9));"), BOTH, ("let v = read(b@kind)", "let o = read(b@kind); let v = u32(1)")),
    "read-only": ("fn f(a: ref<write,Tok>, b: ref<read,Tok>) -> unit { let u = read(b@kind); "
                  "if (u < u32(4)) { store(a@kind, u32(9)); let v = read(b@kind); " + probe("v")
                  + " } else { unit } }", BOTH, ("let v = read(b@kind)", "let v = u")),
    "fields": ("fn f(a: ref<write,u32>, b: ref<write,u32>) -> unit { store(b, u32(1)); store(a, u32(9)); "
               "let v = read(b); " + probe("v") + " }",
               "let p = element(t, i); let q = element(t, j); f(p@kind, q@kind)", ("q@kind", "q@other")),
    "one-ref": ("fn f(a: ref<write,u32>, b: ref<write,u32>) -> unit { put(b, u32(1)); put(a, u32(9)); "
                "let v = get(b); " + probe("v") + " }",
                "let p = element(t, i); f(p@kind, p@kind)", ("f(p@kind, p@kind)", "f(p@kind, p@other)")),
    "inside": ("fn f(a: ref<write,Tok>, b: ref<write,u32>) -> unit { store(b, u32(1)); store(a@kind, u32(9)); "
               "let v = read(b); " + probe("v") + " }", "let q = element(t, j); f(element(t, i), q@kind)",
               ("let v = read(b)", "let v = read(b) % u32(4)")),
    "itself": ("fn f(a: ref<write,Tok>) -> unit { store(a@kind, u32(1)); store(a@kind, u32(9)); "
               "let v = read(a@kind); " + probe("v") + " }", "f(element(t, i))",
               ("store(a@kind, u32(9))", "store(a@other, u32(9))")),
    "span": ("fn f(s: span<write,Tok>, b: ref<write,Tok>) -> unit { if (usize(0) < len(s)) { "
             "let o = element(s, usize(0)); let u = read(o@kind); if (u < u32(4)) { store(b@kind, u32(9)); "
             "let v = read(o@kind); " + probe("v") + " } else { unit } } else { unit } }",
             "f(t, element(t, i))", ("let v = read(o@kind)", "let v = u")),
    "nested": ("fn g(a: ref<write,Tok>, b: ref<write,Tok>) -> unit " + stale("store(a@kind, u32(9));") + "\n"
               + W2 + "{ g(a, b) }", BOTH, ("let v = read(b@kind)", "let v = read(b@kind) % u32(4)")),
    "loop": (W2 + stale(LOOP % "store(a@kind, u32(9))"), BOTH,
             ("let v = read(b@kind)", "let v = read(b@kind) % u32(4)")),
    "arm": (W2 + stale("if (read(a@other) == u32(1)) { store(a@kind, u32(9)) } else { unit };"), BOTH,
            ("let v = read(b@kind)", "let v = read(b@kind) % u32(4)")),
    "pointer": ("fn f(a: ref<write,Tok>) -> unit { let p = ptr_from_ref(a@kind); unit }",
                "f(element(t, i))", ("let p = ptr_from_ref(a@kind);", "let p = read(a@kind);"), POINTER),
    # The callee needs one Array to make a span of it. A copy of the source does.
    "rows": ("fn f(a: ref<write,Array<u8,2>>, b: ref<read,Array<u8,2>>) -> unit { let s = array_span(b); "
             "let d = array_span(a); store(element(d, usize(0)), read(element(s, usize(1)))) }",
             "let rows = Array<Array<u8,2>,2>{Array<u8,2>{u8(1), u8(2)}, Array<u8,2>{u8(3), u8(4)}}; "
             "loan_write(rows) { |r| let u = array_span(r); if (i < len(u)) { if (j < len(u)) { "
             "f(element(u, i), element(u, j)) } else { unit } } else { unit } }",
             ("f(element(u, i), element(u, j))",
              "let b = read(element(u, j)); loan_read(b) { |s| f(element(u, i), s) }"), "CALL-ELEMENT-ALIAS"),
    "bound": ("fn f(a: ref<write,Tok>) -> unit { unit }", "f(element(t, k))",
              ("element(t, k)", "element(t, i)")),
}
CASES = [(f"here-{name}", "local", *case) for name, case in HERE.items()] + [
    (f"there-{name}-{place}", place, *case) for name, case in THERE.items() for place in ("local", "span", "heap")]


def program(place, functions, body):
    act = f"if (i < len(t)) {{ if (j < len(t)) {{ {body} }} else {{ unit }} }} else {{ unit }}"
    span, end = "", "unit"
    take = "let a = Array<Tok,3>{tok(u32(1)), tok(u32(2)), tok(u32(3))};"
    if place == "heap":
        take = "let a = match try_heap_array<Tok>(usize(3)) { None => { return unit; }, Some(h) => { h }, };"
        end = "release_heap(a)"
    if place == "span":
        span = f"fn act(t: span<write,Tok>, i: usize, j: usize, k: usize) -> unit {{ {act} }}\n"
        act = "act(t, i, j, k)"
    return (DECLARATIONS + functions + "\n" + span + "fn go(i: usize, j: usize, k: usize) -> unit {\n    " + take
            + f"\n    loan_write(a) {{ |w| let t = array_span(w); {act} }};\n    {end}\n}}\n"
            + "fn main() -> unit { unit }\n")


def programs(case):
    name, place, functions, body, (old, new), *code = case
    right = [functions.replace(old, new), body.replace(old, new)]
    assert right != [functions, body], name
    return (name, program(place, functions, body), program(place, *right), *(code or [ELEMENT]))
