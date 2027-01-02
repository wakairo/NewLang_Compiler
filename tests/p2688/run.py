"""Carry a heap array in a parameter of a loop, and replace it there (#2688).

usage: run.py NEWLANGC CC SANITIZER PART PARTS

Each program runs with every allocation failing in turn, and its exact order of
allocations and releases is that of one owner at a time. Beside it stand the
programs that break one thing: the length, a number that goes with the array,
the two together, the responsibility, a loan.
"""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

RUN = runpy.run_path(str(Path(__file__).resolve().parent.parent / "p2507" / "run.py"))
SUPPORT, ELEMENT, SCOPE, USED = (
    RUN[name] for name in ("SUPPORT", "ELEMENT", "SCOPE", "USED"))
NUMBER = "INTEGER-ARITHMETIC-PRECISION"

HEAD = """struct Buf { data: HeapArray<u8>, used: usize }
struct Two { l: HeapArray<u8>, r: HeapArray<u8> }
sum Grown { Bigger(HeapArray<u8>), Same(HeapArray<u8>) }
fn end(b: Buf) -> unit { let Buf { data, used } = b; release_heap(data) }
fn end2(t: Two) -> unit { let Two { l, r } = t; release_heap(l); release_heap(r) }
fn grow(b: HeapArray<u8>, m: usize) -> Grown {
    match try_heap_array<u8>(m) { None => { Grown::Same(b) }, Some(c) => {
        loan_read(b) { |r| loan_write(c) { |w| let s = array_span(r); let t = array_span(w);
            loop (i = usize(0)) { if (i < len(s)) { if (i < len(t)) { store(element(t, i), read(element(s, i)));
                continue(i + usize(1)); } else { break unit; } } else { break unit; } } } };
        release_heap(b); Grown::Bigger(c) }, }
}
"""


def main_of(body):
    """Both conditions and two numbers of rounds, from a caller that knows neither."""
    return (HEAD + "fn go(c: bool, n: usize) -> usize {\n" + body + "\n}\nfn main() -> unit {\n"
            + "".join(f"    let r{i} = go({c}, usize({n}));\n"
                      for i, (c, n) in enumerate((("true", 0), ("true", 3), ("false", 3), ("true", 1))))
            + "    unit\n}\n")


def take(name, length, body, no="usize(0)"):
    return f"match try_heap_array<u8>({length}) {{ None => {{ {no} }}, Some({name}) => {{\n{body} }}, }}"


def rounds(slots, step, last, more="continue({0}, i + usize(1));"):
    """Every round is `step`. `last` leaves the loop with everything in hand."""
    return f"loop ({slots}, i = usize(0)) {{ if (i < n) {{ {step} }} else {{ {last} }} }}"


def at(array, index, out="b"):
    return (f"let {out} = loan_read({array}) {{ |r| let q = array_span(r); "
            f"let v = read(element(q, usize({index}))); usize(v) }};")


PUT = "loan_write(x) { |w| let s = array_span(w); store(element(s, usize(1)), u8(4)) };"
RELEASE = "release_heap(x); "
# name: (program, ((label, old, new, code), ...))
CASES = {
    # The same array in every round, then another one of a length that is known.
    "kept": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = h", f"{at('x', 1)} {PUT} continue(x, i + usize(1));", "break x;")
        + f"; {at('t', 1)} release_heap(t); b")), (
        ("dropped", "break x;", "release_heap(x); break h;", USED),
        ("twice", f"{PUT} continue(x", f"{PUT} release_heap(x); continue(x", USED),
        ("left", "release_heap(t); b", "b", SCOPE),
        ("number-only", "break x; } }; " + at("t", 1) + " release_heap(t); b", "break i; } }; t", SCOPE),
        ("outside", "release_heap(t); b", "release_heap(h); b", USED),
        ("bound", "x) { |r| let q = array_span(r); let v = read(element(q, usize(1)))",
         "x) { |r| let q = array_span(r); let v = read(element(q, usize(2)))", ELEMENT))),
    "replaced": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = h", at("x", 1) + take("z", "usize(3)", "release_heap(x); continue(z, i + usize(1));",
                                   "continue(x, i + usize(1));"), "break x;")
        + f"; {at('t', 1)} release_heap(t); b")), (
        ("shorter", "usize(3)", "usize(1)", ELEMENT),
        ("empty", "usize(3)", "usize(0)", ELEMENT),
        ("new-bound", "t) { |r| let q = array_span(r); let v = read(element(q, usize(1)))",
         "t) { |r| let q = array_span(r); let v = read(element(q, usize(2)))", ELEMENT),
        ("old-kept", "release_heap(x); continue(z", "continue(z", SCOPE),
        ("new-kept", "release_heap(x); continue(z", "continue(x", SCOPE),
        ("failure-ends", "None => { continue(x", "None => { release_heap(x); continue(x", USED))),
    "shorter": (main_of(take("h", "usize(3)", "let t = " + rounds(
        "x = h", at("x", 0) + "if (c) { " + take(
            "z", "usize(1)", "release_heap(x); continue(z, i + usize(1));", "break x;")
        + " } else { continue(x, i + usize(1)); }", "break x;")
        + f"; {at('t', 0)} release_heap(t); b")), (
        ("old-length", "element(q, usize(0))", "element(q, usize(2))", ELEMENT),)),
    # The same name after an exchange is another owner (section 34.9).
    "exchanged": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = h", at("x", 1) + "if (c) { " + take(
            "z", "usize(3)", "let old = loan_write(x) { |w| replace(w, z) }; release_heap(old); "
                             "continue(x, i + usize(1));", "break x;")
        + " } else { continue(x, i + usize(1)); }", "break x;")
        + f"; {at('t', 1)} release_heap(t); b")), (
        ("shorter", "usize(3)", "usize(1)", ELEMENT),
        ("old-left", "release_heap(old); ", "", SCOPE))),
    "exchanged-back": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = h", at("x", 1) + take(
            "z", "usize(1)", "let old = loan_write(x) { |w| replace(w, z) }; "
            "let new = loan_write(x) { |w| replace(w, old) }; release_heap(new); continue(x, i + usize(1));",
            "break x;"), "break x;") + f"; {at('t', 1)} release_heap(t); b")), (
        ("other-way", "replace(w, old) }; release_heap(new); continue(x",
         "replace(w, old) }; release_heap(x); continue(new", ELEMENT),)),
    # Two parameters that change places.
    "crossed": (main_of(take("h", "usize(2)", take("k", "usize(4)", "let t = " + rounds(
        "x = h, y = k", at("x", 1) + " continue(y, x, i + usize(1));", "release_heap(y); break x;")
        + f"; {at('t', 1)} release_heap(t); b", "release_heap(h); usize(0)"))), (
        ("second-round", "try_heap_array<u8>(usize(4))", "try_heap_array<u8>(usize(1))", ELEMENT),
        ("same-twice", "continue(y, x,", "continue(x, x,", USED),
        ("one-left", "release_heap(y); break x;", "break x;", SCOPE))),
    "crossed-fields": (main_of(take("h", "usize(2)", take("k", "usize(4)", "let t = " + rounds(
        "x = Two { l: h, r: k }", "let Two { l, r } = x; " + at("l", 1)
        + " continue(Two { l: r, r: l }, i + usize(1));", "break x;")
        + "; end2(t); usize(1)", "release_heap(h); usize(0)"))), (
        ("second-round", "try_heap_array<u8>(usize(4))", "try_heap_array<u8>(usize(1))", ELEMENT),
        ("same-twice", "Two { l: r, r: l }", "Two { l: l, r: l }", USED))),
    # Each round hands every array one place on. What the last place gets is read some rounds later.
    "queue": (main_of(take("h", "usize(2)", take("k", "usize(2)", take("g", "usize(2)", "let t = " + rounds(
        "x = h, y = k, v = g", at("x", 1) + "let m = if (i == usize(2)) { usize(3) } else { usize(2) }; "
        + take("z", "m", "release_heap(x); continue(y, v, z, i + usize(1));",
               "release_heap(y); release_heap(v); break x;"), "release_heap(y); release_heap(v); break x;")
        + f"; {at('t', 1)} release_heap(t); b", "release_heap(h); release_heap(k); usize(0)"),
        "release_heap(h); usize(0)"))), (
        ("all-short", "usize(3) } else { usize(2)", "usize(1) } else { usize(1)", ELEMENT),
        ("one-short", "{ usize(3) }", "{ usize(1) }", ELEMENT))),
    "queue-fields": (main_of(take("h", "usize(2)", take("k", "usize(2)", "let t = " + rounds(
        "x = Two { l: h, r: k }", "let Two { l, r } = x; " + at("l", 1)
        + "let m = if (i == usize(1)) { usize(3) } else { usize(2) }; "
        + take("z", "m", "release_heap(l); continue(Two { l: r, r: z }, i + usize(1));",
               "break Two { l: l, r: r };"), "break x;")
        + "; let Two { l, r } = t; " + at("l", 1) + " release_heap(l); release_heap(r); b",
        "release_heap(h); usize(0)"))), (
        ("all-short", "usize(3) } else { usize(2)", "usize(1) } else { usize(1)", ELEMENT),
        ("one-short", "{ usize(3) }", "{ usize(1) }", ELEMENT))),
    # A number that goes with the array, and the two together.
    "beside": (main_of(take("h", "usize(4)", "let t = " + rounds(
        "x = Buf { data: h, used: usize(1) }", "let low = x@used - usize(1); let Buf { data, used } = x; " + take(
            "z", "usize(2)", "release_heap(data); continue(Buf { data: z, used: low % usize(2) + usize(1) }, "
                             "i + usize(1));", "break Buf { data: data, used: used };"), "break x;")
        + "; let u = t@used - usize(1); end(t); u")), (
        ("no-longer", "low % usize(2) + usize(1)", "low % usize(2)", NUMBER),)),
    "together": (main_of(take("h", "usize(4)", "let t = " + rounds(
        "x = Buf { data: h, used: usize(4) }", "let Buf { data, used } = x; "
        "let b = loan_read(data) { |r| let s = array_span(r); if (used <= len(s)) { "
        "if (usize(1) <= used) { usize(read(element(s, used - usize(1)))) } else { usize(0) } } else { usize(9) } }; "
        + take("z", "usize(2)", "release_heap(data); continue(Buf { data: z, used: usize(2) }, i + usize(1));",
               "break Buf { data: data, used: used };"), "break x;") + "; end(t); usize(1)")), (
        # The numbers of one edge do not go with the array of another.
        ("unproved", "if (used <= len(s))", "if (used <= usize(4))", ELEMENT),
        ("array-left", "release_heap(data); continue", "continue", SCOPE))),
    # A field that the round exchanges in place.
    "exchanged-field": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = Buf { data: h, used: usize(1) }",
        "let b = loan_read(x) { |r| usize(read(element(array_span(r@data), usize(1)))) }; " + take(
            "z", "usize(3)", "let old = loan_write(x) { |w| replace(w@data, z) }; release_heap(old); "
                             "if (c) { continue(x, i + usize(1)); } else { break x; }", "break x;"), "break x;")
        + "; end(t); usize(1)")), (
        ("shorter", "usize(3)", "usize(1)", ELEMENT),
        ("old-left", "release_heap(old); ", "", SCOPE))),
    # No loan crosses an edge.
    "lent": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = h", "let b = loan_read(x) { |r| len(array_span(r)) }; continue(x, i + usize(1));", "break x;")
        + "; release_heap(t); usize(1)")), (
        ("still", "|r| len(array_span(r)) }; continue(x, i + usize(1));",
         "|r| let s = array_span(r); continue(x, i + usize(1)); };", "P14-CONTROL-CONTEXT"),
        ("span-kept", "|r| len(array_span(r)) };", "|r| array_span(r) };", "P8-EXIT-DEPENDENCY"))),
    # An early return settles what its round holds.
    "returned": (main_of(take("h", "usize(2)", "let t = " + rounds(
        "x = h", "if (c) { let b = loan_read(x) { |r| len(array_span(r)) }; release_heap(x); return b; } "
        "else { continue(x, i + usize(1)); }", "break x;") + "; release_heap(t); usize(1)")), (
        ("left", "release_heap(x); return b;", "return b;", SCOPE),)),
    "all-returned": (main_of(take("h", "usize(2)", rounds(
        "x = h", "continue(x, i + usize(1));", "release_heap(x); return i;"))), (
        ("left", "release_heap(x); return", "return", SCOPE),)),
}


def apart(text):
    """The same loop in a function that receives what it starts with. Its definition knows no length."""
    text = re.sub(r"(read|store)(\(element\((\w+|array_span\(r@data\)), usize\((\d)\)\)(, u8\(4\))?\))",
                  lambda m: f"if (usize({m[4]}) < len({m[3]})) {{ {m[0]} }} else {{ "
                            + ("u8(0)" if m[1] == "read" else "unit") + " }", text)
    start = text.index("loop (", text.index("fn go("))
    end, depth = text.index("i = usize(0)) {", start) + 14, 0
    while True:
        depth += {"{": 1, "}": -1}.get(text[end], 0)
        end += 1
        if depth == 0:
            break
    loop = text[start:end]
    kind = ("Buf" if "= Buf {" in loop else "Two" if "= Two {" in loop else "HeapArray<u8>") if text[:start].endswith("let t = ") else "usize"
    names = [name for name in "hkg" if re.search(rf"[=:] {name}\b", loop)]
    formals = "".join(f"{name}: HeapArray<u8>, " for name in names)
    call = f"way({''.join(name + ', ' for name in names)}c, n)"
    if "return b;" in loop or not names:
        return None
    return (text[:start] + call + text[end:]).replace(
        "fn go(", f"fn way({formals}c: bool, n: usize) -> {kind} {{ {loop} }}\nfn go(")


def growing(direct):
    """Append n bytes. The array takes another length each time that it is full."""
    loop = """loop (b = first, used = usize(0)) {
        if (used < n) {
            let room = loan_read(b) { |r| len(array_span(r)) };
            if (used < room) {
                loan_write(b) { |w| store(element(array_span(w), used), u8(used % usize(7))) };
                continue(b, used + usize(1));
            } else {
                let more = if (room < usize(1000)) { room + room + usize(1) } else { n };
                match GROW { Bigger(c) => { continue(c, used); }, Same(c) => { break c; }, }
            }
        } else { break b; }
    }"""
    made = ("(match try_heap_array<u8>(more) { None => { Grown::Same(b) }, Some(c) => { "
            "loan_read(b) { |r| loan_write(c) { |w| let s = array_span(r); let t = array_span(w); "
            "loop (i = usize(0)) { if (i < len(s)) { if (i < len(t)) { store(element(t, i), read(element(s, i))); "
            "continue(i + usize(1)); } else { break unit; } } else { break unit; } } } }; "
            "release_heap(b); Grown::Bigger(c) }, })")
    if direct == "call":
        body = f"fn fill(first: HeapArray<u8>, n: usize) -> HeapArray<u8> {{\n    {loop.replace('GROW', 'grow(b, more)')}\n}}\n"
        use = "fill(first, n)"
    else:
        body, use = "", loop.replace("match GROW", f"let g = {made[1:-1]}; match g")
    return HEAD + body + f"""fn check(n: usize, all: bool) -> unit {{
    match try_heap_array<u8>(usize(0)) {{ None => {{ unit }}, Some(first) => {{
        let t = {use};
        let good = loan_read(t) {{ |r| let s = array_span(r); loop (i = usize(0)) {{
            if (i < n) {{ if (i < len(s)) {{ if (read(element(s, i)) == u8(i % usize(7))) {{ continue(i + usize(1)); }}
                else {{ break false; }} }} else {{ break false; }} }} else {{ break true; }} }} }};
        release_heap(t); if (all) {{ assert(good) }} else {{ unit }} }}, }}
}}
fn main() -> unit {{ check(usize(20), ALL) }}
"""


def main(compiler, host, sanitizer, part, parts):
    part, parts = int(part), int(parts)
    with TemporaryDirectory(prefix="p2688-") as temporary:
        work = Path(temporary)

        def runs(name, text, traces):
            path = work / f"{name}.nl"
            path.write_text(text)
            RUN["observed"](work, compiler, host, sanitizer, path, traces)

        for name, (text, breaks) in list(CASES.items())[part::parts]:
            for way, put in ("", str), ("-apart", apart):
                if not put(text):
                    continue
                runs(f"{name}{way}", put(text), dict.fromkeys(range(6)))
                for label, old, new, code in breaks:
                    if way and code in (ELEMENT, NUMBER):
                        continue
                    assert text.count(old) >= 1, (name, label)
                    path = work / f"{name}-{label}{way}.nl"
                    path.write_text(put(text.replace(old, new)))
                    result = SUPPORT["run"](compiler, "--check", path)
                    assert result.returncode == 3 and f"[{code}]".encode() in result.stderr, (
                        name, label, way, code, result.returncode, result.stderr, path.read_text())
        if part == 0:
            grown = "A1:1x1 A2:3x1 F1 A3:7x1 F2 A4:15x1 F3 A5:31x1 F4 F5"
            for way in ("call", "direct"):
                text = growing(way)
                runs(f"growing-{way}", text.replace("ALL", "true"), {0: grown})
                runs(f"growing-{way}-fails", text.replace("ALL", "false"), {
                    1: "N1:1x1", 3: "A1:1x1 A2:3x1 F1 N3:7x1 F2", 5: grown[:grown.index("A5")] + "N5:31x1 F4"})
    print("p2688: heap arrays in the parameters of a loop")


if __name__ == "__main__":
    main(*sys.argv[1:])
