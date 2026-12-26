"""Read and write one field of one element, in place and through a function.

Each operation runs on a local Array, a span parameter and a heap array, with a
constant index and with a variable one.  `PAIRS` passes two refs that name one
element in the first run and two in the second.  `ROWS` passes an element that is
itself an Array.
"""

DECLARATIONS = """struct Tok { kind: u32, start: i32, at: Point }
struct Point { x: u8, y: u8 }
fn tok(n: u32) -> Tok {
    Tok { kind: n, start: i32(-1), at: Point { x: u8(4), y: u8(5) } }
}
fn check(t: span<read,Tok>, i: usize, kind: u32, start: i32, y: u8) -> unit {
    if (i < len(t)) {
        let e = element(t, i);
        let k = read(e@kind);
        let s = read(e@start);
        let at = read(e@at);
        let p = at@y;
        assert(k == kind); assert(s == start); assert(p == y)
    } else { assert(usize(1) == usize(0)) }
}
fn set(r: ref<write,i32>, v: i32) -> unit { store(r, v) }
fn get(r: ref<read,i32>) -> i32 { read(r) }
fn fill(e: ref<write,Tok>, kind: u32, start: i32) -> unit { store(e@kind, kind); store(e@start, start) }
fn bump(e: ref<write,Tok>) -> u32 {
    let k = read(e@kind);
    if (k < u32(100)) { store(e@kind, k + u32(1)) } else { store(e@kind, u32(0)) };
    read(e@kind)
}
fn whole(e: ref<write,Tok>, n: u32) -> unit { store(e, tok(n)) }
fn twice(e: ref<write,Tok>) -> u32 { let a = bump(e); let b = bump(e); set(e@start, i32(6)); b }
fn exchange(a: ref<write,Tok>, b: ref<write,Tok>) -> unit { let x = read(a); store(a, read(b)); store(b, x) }
fn carry(to: ref<write,i32>, from: ref<read,i32>) -> unit { store(to, read(from)) }
"""
E = "let e = element(t, i); "
# name: what element i does, then kind, start and at.y of the element
OPERATIONS = {
    "store": (E + "store(e@start, i32(7))", (2, 7, 5)),
    "two": (E + "store(e@start, i32(7)); store(e@kind, u32(9))", (9, 7, 5)),
    "replace": (E + "let old = replace(e@kind, u32(8)); assert(old == u32(2))", (8, -1, 5)),
    "read-write": (E + "let k = read(e@kind); store(e@start, if (k == u32(2)) { i32(3) } else { i32(4) })",
                   (2, 3, 5)),
    "product": (E + "store(e@at, Point { x: u8(1), y: u8(9) })", (2, -1, 9)),
    "arm": (E + "if (i == usize(1)) { store(e@start, i32(7)) } else { store(e@kind, u32(1)) }",
            (2, 7, 5)),
    "loop": ("let done = loop (n = u32(0)) { if (n < u32(3)) { " + E
             + "store(e@kind, n); continue(n + u32(1)); } else { break unit; } }; unit", (2, -1, 5)),
    "call-scalar": (E + "set(e@start, i32(7)); let v = get(e@start); assert(v == i32(7))",
                    (2, 7, 5)),
    "call-product": ("fill(element(t, i), u32(4), i32(5))", (4, 5, 5)),
    "call-named": (E + "let k = bump(e); assert(k == u32(3))", (3, -1, 5)),
    "call-nested": ("let k = twice(element(t, i)); assert(k == u32(4))", (4, 6, 5)),
    "call-whole": ("whole(element(t, i), u32(3))", (3, -1, 5)),
    "call-loop": ("let done = loop (n = u32(0)) { if (n < u32(3)) { let k = bump(element(t, i)); "
                  "continue(n + u32(1)); } else { break unit; } }; unit", (5, -1, 5)),
    "exchange": ("exchange(element(t, i), element(t, usize(0))); "
                 "exchange(element(t, usize(0)), element(t, i))", (2, -1, 5)),
    "carry": (E + "let z = element(t, usize(2)); store(z@start, i32(11)); carry(e@start, z@start); "
              "store(z@start, i32(-1))", (2, 11, 5)),
}
PLACES = ("local", "span", "heap")
INDICES = ("constant", "variable")
CELLS = [(name, place, index) for name in OPERATIONS for place in PLACES for index in INDICES]


def guarded(body, index):
    if index == "constant":
        body = body.replace("(t, i)", "(t, usize(1))").replace("i == usize(1)", "usize(1) == usize(1)")
    return ("if (usize(3) == len(t)) { if (i < usize(3)) { " + body
            + " } else { unit } } else { unit }")


def program(name, place, index):
    body, (kind, start, y) = OPERATIONS[name]
    act = guarded(body, index)
    checks = "loan_read(a) { |r| let s = array_span(r); " + "; ".join(
        f"check(s, usize({n}), {want})" for n, want in enumerate((
            "u32(1), i32(-1), u8(5)", f"u32({kind}), i32({start}), u8({y})",
            "u32(3), i32(-1), u8(5)"))) + " };\n"
    span = f"fn act(t: span<write,Tok>, i: usize) -> unit {{ {act} }}\n"
    inside = "act(t, i)" if place == "span" else act
    if place == "heap":
        take = ("let a = match try_heap_array<Tok>(usize(3)) { None => { return unit; }, Some(h) => { h }, };\n"
                "    loan_write(a) { |w| let t = array_span(w); store(element(t, usize(0)), tok(u32(1))); "
                "store(element(t, usize(1)), tok(u32(2))); store(element(t, usize(2)), tok(u32(3))) };\n")
        end = "    release_heap(a)\n"
    else:
        take, end = "let a = Array<Tok,3>{tok(u32(1)), tok(u32(2)), tok(u32(3))};\n", "    unit\n"
    return (DECLARATIONS + (span if place == "span" else "") + "fn go(i: usize) -> unit {\n    " + take
            + "    loan_write(a) { |w| let t = array_span(w); " + inside + " };\n    " + checks + end
            + "}\nfn main() -> unit { go(usize(1)) }\n")
