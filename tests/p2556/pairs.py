"""Two refs that may name one element, and elements that are Arrays."""

DECLARATIONS = """struct Tok { kind: u32, other: u32 }
fn tok(n: u32) -> Tok { Tok { kind: n, other: n } }
fn is(t: span<read,Tok>, i: usize, k: u32) -> unit {
    if (i < len(t)) { let e = element(t, i); let v = read(e@kind); assert(v == k) }
    else { assert(usize(1) == usize(0)) }
}
fn put(r: ref<write,u32>, v: u32) -> unit { store(r, v) }
fn get(r: ref<read,u32>) -> u32 { read(r) }
fn half(x: u32) -> u32 { x / u32(2) }
"""
W2 = "fn f(a: ref<write,Tok>, b: ref<write,Tok>) -> unit "
WR = "fn f(a: ref<write,Tok>, b: ref<read,Tok>) -> unit "
BOTH = "f(element(t, i), element(t, j))"
# name: function, call, the kinds after i == j == 1, and after i == 1 and j == 2
PAIRS = {
    "swap": (W2 + "{ let x = read(a); store(a, read(b)); store(b, x) }", BOTH,
             (1, 2, 3, 4), (1, 3, 2, 4)),
    "fields": (W2 + "{ store(a@kind, u32(7)); let v = read(b@kind); store(b@kind, half(v) + u32(1)) }",
               BOTH, (1, 4, 3, 4), (1, 7, 2, 4)),
    "scalars": ("fn f(a: ref<write,u32>, b: ref<write,u32>) -> unit "
                "{ let x = replace(a, u32(9)); store(b, half(x)) }",
                "let p = element(t, i); let q = element(t, j); let k = q@kind; f(p@kind, k)",
                (1, 1, 3, 4), (1, 9, 1, 4)),
    "mixed": ("fn f(a: ref<write,Tok>, b: ref<write,u32>) -> unit "
              "{ store(b, u32(8)); let v = read(a@kind); store(a@kind, half(v)) }",
              "let q = element(t, j); f(element(t, i), q@kind)", (1, 4, 3, 4), (1, 1, 8, 4)),
    "span": ("fn f(s: span<write,Tok>, b: ref<write,u32>) -> unit { put(b, u32(8)); if (usize(1) < len(s)) { "
             "let e = element(s, usize(1)); let v = read(e@kind); store(e@kind, half(v)); "
             "let w = get(b); put(b, half(w)) } else { unit } }",
             "let q = element(t, j); f(t, q@kind)", (1, 2, 3, 4), (1, 1, 4, 4)),
    "nested": ("fn g(a: ref<write,Tok>, b: ref<read,Tok>) -> unit { store(a@kind, half(read(b@kind))) }\n"
               + W2 + "{ g(a, b); put(b@kind, u32(6)); g(b, a) }", BOTH, (1, 3, 3, 4), (1, 1, 0, 4)),
    "loop": (WR + "{ let d = loop (n = u32(0)) { if (n < u32(3)) { store(a@kind, half(read(b@kind))); "
             "continue(n + u32(1)); } else { break unit; } }; unit }", BOTH, (1, 0, 3, 4), (1, 1, 3, 4)),
    "arm": (WR + "{ let v = read(b@kind); if (v == u32(2)) { store(a@kind, u32(5)) } "
            "else { store(a@other, u32(5)) }; put(a@kind, half(read(b@kind))) }",
            BOTH, (1, 2, 3, 4), (1, 1, 3, 4)),
    "exchange": ("", "let p = element(t, i); let q = element(t, j); swap(p@kind, q@kind)",
                 (1, 2, 3, 4), (1, 3, 2, 4)),
}
PLACES = ("local", "span", "heap")


def within(place, element, count, first, act, parameters):
    """Take the elements, lend them to act, and name the end of the function."""
    span = ""
    if place == "heap":
        take = (f"let a = match try_heap_array<{element}>(usize({count})) "
                "{ None => { return unit; }, Some(h) => { h }, };\n    loan_write(a) { |w| let t = array_span(w); "
                + "; ".join(f"store(element(t, usize({n})), {first(n)})" for n in range(count)) + " };\n")
    else:
        take = f"let a = Array<{element},{count}>{{" + ", ".join(map(first, range(count))) + "};\n"
    if place == "span":
        span = (f"fn act(t: span<write,{element}>, " + ", ".join(f"{p}: usize" for p in parameters)
                + f") -> unit {{ {act} }}\n")
        act = f"act(t, {', '.join(parameters)})"
    return span, (f"    {take}    loan_write(a) {{ |w| let t = array_span(w); {act} }};\n",
                  "    release_heap(a)\n" if place == "heap" else "    unit\n")


def pair(name, place):
    function, call, same, apart = PAIRS[name]
    act = f"if (i < len(t) && j < len(t)) {{ {call} }} else {{ unit }}"
    span, (body, end) = within(place, "Tok", 4, lambda n: f"tok(u32({n + 1}))", act, "ij")
    checks = "".join(f" is(s, usize({n}), k{n});" for n in range(4))
    calls = "; ".join(f"go(usize(1), usize({j}), " + ", ".join(f"u32({k})" for k in kinds) + ")"
                      for j, kinds in ((1, same), (2, apart)))
    return (DECLARATIONS + function + "\n" + span
            + "fn go(i: usize, j: usize, k0: u32, k1: u32, k2: u32, k3: u32) -> unit {\n" + body
            + f"    loan_read(a) {{ |r| let s = array_span(r);{checks} unit }};\n" + end
            + f"}}\nfn main() -> unit {{ {calls} }}\n")


ROW = "Array<u8,4>"
ROW_FUNCTIONS = f"""fn last(row: ref<write,{ROW}>, v: u8) -> unit {{ store(element(array_span(row), usize(3)), v) }}
fn total(row: ref<read,{ROW}>) -> u32 {{
    let s = array_span(row);
    u32(read(element(s, usize(0)))) + u32(read(element(s, usize(3))))
}}
fn at(row: ref<write,{ROW}>, k: usize, v: u8) -> unit {{
    let s = array_span(row);
    if (k < len(s)) {{ store(element(s, k), v) }} else {{ unit }}
}}
fn all(row: ref<write,{ROW}>, v: u8) -> unit {{
    let s = array_span(row);
    loop (i = usize(0)) {{
        if (i < len(s)) {{ store(element(s, i), v); continue(i + usize(1)); }} else {{ return unit; }}
    }}
}}
"""
# name: what element i does, and the total of its first and last number
ROWS = {
    "last": ("last(element(t, i), u8(7))", 8),
    "named": ("let r = element(t, i); at(r, usize(0), u8(5)); last(r, u8(6))", 11),
    "all": ("all(element(t, i), u8(6))", 12),
    "whole": (f"store(element(t, i), {ROW}{{u8(9), u8(9), u8(9), u8(9)}})", 18),
}


def row(name, place, index):
    body, want = ROWS[name]
    if index == "constant":
        body = body.replace("(t, i)", "(t, usize(1))")
    act = f"if (usize(3) == len(t)) {{ if (i < usize(3)) {{ {body} }} else {{ unit }} }} else {{ unit }}"
    span, (body, end) = within(place, ROW, 3, lambda _: f"{ROW}{{u8(1), u8(2), u8(3), u8(4)}}", act, "i")
    totals = "".join(f"    let x{n} = loan_read(a) {{ |r| let t = array_span(r); if (usize(3) == len(t)) "
                     f"{{ total(element(t, usize({n}))) }} else {{ u32(0) }} }}; assert(x{n} == u32({total}));\n"
                     for n, total in enumerate((5, want, 5)))
    return (ROW_FUNCTIONS + span + "fn go(i: usize) -> unit {\n" + body + totals + end
            + "}\nfn main() -> unit { go(usize(1)) }\n")


# C passes the elements.
ENTRY = """fn bump(r: ref<write,u32>, by: u32) -> bool {
    let old = read(r);
    if (old <= u32(1000) && by <= u32(1000)) { store(r, old + by); true } else { false }
}
fn drain(to: ref<write,u32>, from: ref<write,u32>) -> unit { store(to, read(from)); store(from, u32(0)) }
export(c) fn histogram(nonnull s: span<read,u8>, nonnull bins: ref<write,Array<u32,4>>) -> bool {
    let b = array_span(bins);
    loop (i = usize(0)) {
        if (i < len(s)) {
            let k = usize(read(element(s, i)) / u8(64));
            if (k < len(b)) {
                if (bump(element(b, k), u32(1))) { continue(i + usize(1)); } else { return false; }
            } else { return false; }
        } else { return true; }
    }
}
export(c) fn collect(nonnull s: span<write,u32>, i: usize, j: usize) -> bool {
    if (i < len(s) && j < len(s)) {
        let e = element(s, i);
        let k = bump(e, u32(5));
        drain(element(s, j), e);
        k
    } else { false }
}
"""
HOST = """#include "entry.h"
int main(void)
{
    const uint8_t s[5] = {0, 64, 200, 255, 65};
    uint32_t bins[4] = {0}, v[3] = {1, 2, 3};
    if (!histogram(s, 5, bins) || bins[0] != 1 || bins[1] != 2 || bins[2] != 0 || bins[3] != 2)
        return 1;
    if (!collect(v, 3, 1, 2) || v[0] != 1 || v[1] != 0 || v[2] != 7)
        return 2;
    if (!collect(v, 3, 2, 2) || v[2] != 0 || collect(v, 3, 3, 0))
        return 3;
    return 0;
}
"""
