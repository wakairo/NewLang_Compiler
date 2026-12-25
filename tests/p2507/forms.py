"""Check where a heap array can go, and that every other place refuses it.

An accepted form runs natively under the same allocator observer as run.py.
A refused form names its check, so a wrong reason also fails.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
RUN = runpy.run_path(str(HERE / "run.py"))
SUPPORT, main_of, take, observed = (
    RUN[name] for name in ("SUPPORT", "main_of", "take", "observed"))
HEAP = "HeapArray<u8>"
NONE = f"Option<{HEAP}>::None"
TEXT = f"struct Text {{ data: {HEAP}, used: usize }}\n"
END = f"""fn end(o: Option<{HEAP}>) -> unit {{
    match o {{ None => {{ unit }}, Some(a) => {{ release_heap(a) }}, }}
}}
"""
A = take("a", "u8", "usize(3)")
B = take("b", "u8", "usize(5)", "release_heap(a); ")
PACK = "let t = Text { data: a, used: usize(0) };"
OPEN = "let Text { data, used } = t;"
LONG = "let n = loan_read({}) {{ |r| len(array_span(r)) }}; assert(n == usize({}));"
PAIR = f"c: bool, a: {HEAP}, b: {HEAP}"
MAYBE = f"c: bool, n: usize) -> Option<{HEAP}>"
UNIT = main_of("unit;")

ACCEPTED = {
    "option-local": END + main_of(
        "let o = try_heap_array<u8>(usize(3));", "end(o);"),
    "option-argument": END + main_of(
        "end(try_heap_array<u8>(usize(3)));", f"end({NONE});", A,
        f"end(Option<{HEAP}>::Some(a));"),
    "option-through": END + f"fn id(o: Option<{HEAP}>) -> Option<{HEAP}> {{ o }}\n" + main_of(
        "end(id(try_heap_array<u8>(usize(3))));"),
    "option-if": END + f"""fn pick({MAYBE} {{
    if (c) {{ try_heap_array<u8>(n) }} else {{ {NONE} }}
}}
""" + main_of("end(pick(true, usize(2)));", "end(pick(false, usize(2)));"),
    "option-two-trials": END + """fn use(c: bool, n: usize, m: usize) -> unit {
    let o = if (c) { try_heap_array<u8>(n) } else { try_heap_array<u8>(m) };
    end(o)
}
""" + main_of("use(true, usize(3), usize(2));", "use(false, usize(3), usize(2));"),
    "option-returns": f"""fn pick({MAYBE} {{
    if (c) {{ return {NONE}; }} else {{ unit }};
    if (n < usize(9)) {{ return try_heap_array<u8>(n); }} else {{ unit }};
    try_heap_array<u8>(usize(9))
}}
""" + END + main_of("end(pick(false, usize(2)));", "end(pick(true, usize(2)));",
                    "end(pick(false, usize(20)));"),
    "option-late-some": f"""fn pick(c: bool, a: {HEAP}) -> Option<{HEAP}> {{
    if (c) {{ release_heap(a); return {NONE}; }} else {{ unit }};
    Option<{HEAP}>::Some(a)
}}
""" + main_of(A, "match pick(false, a) {",
              "    None => { assert(usize(0) == usize(1)); unit },",
              "    Some(k) => { " + LONG.format("k", 3) + " release_heap(k) },", "};"),
    "option-known": main_of(
        A, f"let o = Option<{HEAP}>::Some(a);",
        "let b = match o { None => { return unit; }, Some(k) => { k }, };",
        LONG.format("b", 3), "release_heap(b);"),
    # The arm that these lengths never take is a right part of the function.
    "one-array-twice": """fn first(s: span<read,u8>, t: span<read,u8>) -> u8 {
    if (len(s) <= len(t)) {
        if (usize(0) < len(s)) { read(element(t, usize(0))) } else { u8(2) }
    } else { read(element(s, len(t))) }
}
""" + main_of(A, "let x = loan_read(a) { |r| first(array_span(r), array_span(r)) };",
              "release_heap(a);"),
    "option-known-arm": END + f"""fn same(c: bool, a: {HEAP}) -> Option<{HEAP}> {{
    let k = if (c) {{
        let o = Option<{HEAP}>::Some(a);
        match o {{ None => {{ return {NONE}; }}, Some(k) => {{ k }}, }}
    }} else {{ a }};
    Option<{HEAP}>::Some(k)
}}
""" + main_of(A, "end(same(true, a));", B.replace("release_heap(a); ", ""), "end(same(false, b));"),
    "option-known-none": main_of(
        f"let o = {NONE};",
        "match o { None => { unit }, Some(a) => { release_heap(a); return unit; }, };"),
    "both-return": f"""fn one({PAIR}) -> {HEAP} {{
    if (c) {{ release_heap(b); return a; }} else {{ release_heap(a); return b; }}
}}
""" + main_of(A, B, "let k = one(true, a, b);", LONG.format("k", 3), "release_heap(k);"),
    "both-return-some": END + f"""fn one(c: bool, a: {HEAP}) -> Option<{HEAP}> {{
    if (c) {{ return Option<{HEAP}>::Some(a); }} else {{ release_heap(a); return {NONE}; }}
}}
""" + main_of(A, "end(one(true, a));", B.replace("release_heap(a); ", ""), "end(one(false, b));"),
    "both-return-struct": TEXT + f"""fn one({PAIR}) -> Text {{
    if (c) {{ release_heap(b); return Text {{ data: a, used: usize(1) }}; }}
    else {{ release_heap(a); return Text {{ data: b, used: usize(2) }}; }}
}}
""" + main_of(A, B, "let t = one(false, a, b);", OPEN, LONG.format("data", 5),
              "release_heap(data);"),
    "both-arms": f"""fn one({PAIR}) -> {HEAP} {{
    if (c) {{ release_heap(b); a }} else {{ release_heap(a); b }}
}}
""" + main_of(A, B, "let k = one(false, a, b);", LONG.format("k", 5), "release_heap(k);"),
    "loop-result": main_of(
        "let b = loop (i = usize(1)) {",
        "    match try_heap_array<u8>(i) {",
        "        None => { return unit; },",
        "        Some(a) => {",
        "            if (i < usize(3)) { release_heap(a); continue(i + usize(1)); }",
        "            else { break a; }",
        "        },",
        "    }",
        "};", LONG.format("b", 3), "release_heap(b);"),
    "loop-writes": main_of(
        A, "loop (i = usize(0)) {",
        "    if (i < usize(4)) {",
        "        loan_write(a) { |w| let s = array_span(w);",
        "            if (i < len(s)) { store(element(s, i), u8(1)) } else { unit } };",
        "        continue(i + usize(1));",
        "    } else { break unit; }",
        "};", "release_heap(a);"),
    "field-loan": TEXT + main_of(
        A, PACK,
        "loan_write(t@data) { |w| let s = array_span(w);",
        "    if (usize(2) < len(s)) { store(element(s, usize(2)), u8(4)) } else { unit } };",
        "let x = loan_read(t@data) { |r| let s = array_span(r);",
        "    if (usize(2) < len(s)) { read(element(s, usize(2))) } else { u8(4) } };",
        "assert(x == u8(4));", OPEN, "release_heap(data);"),
    "field-known-index": TEXT + main_of(
        A, PACK,
        "loan_write(t@data) { |w| let s = array_span(w); store(element(s, usize(1)), u8(4)) };",
        "let z = same(t);",
        "let x = loan_read(z) { |r| read(element(array_span(r@data), usize(1))) };",
        "let Text { data, used } = z;", "release_heap(data);").replace(
            "fn main", "fn same(t: Text) -> Text { t }\nfn main"),
    "struct-result": TEXT + f"""fn make(a: {HEAP}, c: bool) -> Text {{
    if (c) {{ return Text {{ data: a, used: usize(1) }}; }} else {{ unit }};
    Text {{ data: a, used: usize(0) }}
}}
""" + main_of(A, "let t = make(a, true);", "let u = t@used; assert(u == usize(1));",
              OPEN, "release_heap(data);"),
    "struct-loop": TEXT + """fn fill(t: ref<write,Text>, v: u8) -> unit {
    loop (i = usize(0)) {
        let s = array_span(t@data);
        if (i < len(s)) {
            store(element(s, i), v);
            store(t@used, i + usize(1));
            continue(i + usize(1));
        } else { return unit; }
    }
}
""" + main_of(A, PACK, "loan_write(t) { |w| fill(w, u8(3)) };",
              "let u = t@used; assert(u == usize(3));", OPEN, "release_heap(data);"),
    "struct-inside": TEXT + """struct Out { t: Text, k: u8 }
fn put(o: ref<write,Out>) -> unit { store(o@k, u8(4)) }
""" + main_of(A, PACK, "let o = Out { t: t, k: u8(1) };", "loan_write(o) { |w| put(w) };",
              "let Out { t: z, k } = o;", "assert(k == u8(4));",
              "let Text { data, used } = z;", "release_heap(data);"),
    "two-fields": """struct Two { a: HeapArray<u8>, b: HeapArray<u16> }
fn put(t: ref<write,Two>) -> unit {
    let x = array_span(t@a);
    let y = array_span(t@b);
    if (usize(2) < len(x)) { store(element(x, usize(2)), u8(1)) } else { unit };
    if (usize(3) < len(y)) { store(element(y, usize(3)), u16(2)) } else { unit }
}
""" + main_of(A, take("b", "u16", "usize(5)", "release_heap(a); "),
              "let t = Two { a: a, b: b };", "loan_write(t) { |w| put(w) };",
              LONG.format("t@a", 3), "let Two { a: x, b: y } = t;",
              "release_heap(y);", "release_heap(x);"),
    "element-struct": "struct Pt { x: u8, y: u32 }\n" + main_of(
        take("a", "Pt", "usize(3)"),
        "let x = loan_write(a) { |w| let s = array_span(w);",
        "    if (usize(1) < len(s)) {",
        "        store(element(s, usize(1)), Pt { x: u8(1), y: u32(7) });",
        "        let p = read(element(s, usize(1)));",
        "        p@y",
        "    } else { u32(7) } };",
        "assert(x == u32(7));", "release_heap(a);"),
    "element-array": """fn fill(s: span<write,Array<u16,3>>, v: Array<u16,3>) -> unit {
    loop (i = usize(0)) {
        if (i < len(s)) { store(element(s, i), v); continue(i + usize(1)); }
        else { return unit; }
    }
}
fn last(s: span<read,Array<u16,3>>) -> u16 {
    if (usize(2) < len(s)) {
        let e = read(element(s, usize(2)));
        loan_read(e) { |r| read(element(array_span(r), usize(1))) }
    } else { u16(5) }
}
""" + main_of(
        take("a", "Array<u16,3>", "usize(3)"),
        "let zero = loan_read(a) { |r| last(array_span(r)) }; assert(zero == u16(0));",
        "loan_write(a) { |w| fill(array_span(w), Array<u16,3>{u16(4), u16(5), u16(6)}) };",
        "let x = loan_read(a) { |r| last(array_span(r)) }; assert(x == u16(5));",
        "release_heap(a);"),
    "element-byte": main_of(take("a", "byte", "usize(3)"), "release_heap(a);"),
    "beside-allocation": "struct S { x: u8 }\n" + main_of(
        A, "match try_allocate_one<S>() {", "    None => { unit },",
        "    Some(g) => { let OneBacking { allocation, raw } = g; deallocate(allocation, raw); },",
        "};", "release_heap(a);"),
    "callee-condition": """fn f(s: span<read,u8>) -> u8 {
    if (usize(5) < len(s)) {
        read(element(subspan(s, usize(2), usize(3)), usize(0)))
    } else { u8(0) }
}
""" + main_of(A, "let x = loan_read(a) { |r| f(array_span(r)) };", "release_heap(a);"),
}

EXCHANGE, SCOPE, USED, LENT, ELEMENT, SUBSPAN = (
    RUN[name] for name in ("EXCHANGE", "SCOPE", "USED", "LENT", "ELEMENT", "SUBSPAN"))
KIND = "HEAP-ARRAY-ELEMENT"


GRANT = ("    None => { unit },",
         "    Some(g) => { let OneBacking { allocation, raw } = g; deallocate(allocation, raw); },",
         "};")


def through(body, more="", result="unit"):
    return TEXT + f"fn f(t: ref<write,Text>{more}) -> {result} {{ {body} }}\n" + UNIT


REFUSED = {
    # Nothing can take the array out of its place while its parts are lent.
    "swap": (main_of(A, B, "loan_write(a) { |x| loan_write(b) { |y| swap(x, y) } };",
                     "release_heap(a);", "release_heap(b);"), EXCHANGE),
    "replace-local": (main_of(A, B, "let c = loan_write(a) { |x| replace(x, b) };",
                              "release_heap(a);", "release_heap(c);"), EXCHANGE),
    "replace-field-loan": (TEXT + main_of(
        A, B, PACK, "let c = loan_write(t@data) { |x| replace(x, b) };", OPEN,
        "release_heap(data);", "release_heap(c);"), EXCHANGE),
    "replace-field": (through("replace(t@data, a)", f", a: {HEAP}", HEAP), EXCHANGE),
    "store-field": (through("store(t@data, a)", f", a: {HEAP}"), EXCHANGE),
    "store-struct": (through("store(t, a)", ", a: Text"), EXCHANGE),
    "read-field": (through("read(t@data)", "", HEAP), EXCHANGE),
    "read-local-field": (TEXT + main_of(A, PACK, "let b = t@data;", "release_heap(b);"),
                         EXCHANGE),
    "read-ref": (main_of(A, "let b = loan_read(a) { |r| read(r) };", "release_heap(a);",
                         "release_heap(b);"), EXCHANGE),
    # Places that this version leaves out.
    "ref-formal": (f"fn f(r: ref<read,{HEAP}>) -> usize {{ len(array_span(r)) }}\n"
                   + main_of(A, "release_heap(a);"), "P2-SYNTAX-UNSUPPORTED"),
    "option-field": (f"struct O {{ a: Option<{HEAP}> }}\n" + UNIT, "PRODUCT-MEMBER-TYPE"),
    "option-struct": (TEXT + main_of(
        A, "let o = Option<Text>::Some(Text { data: a, used: usize(0) });",
        "match o { None => { unit }, Some(t) => { " + OPEN + " release_heap(data) }, };"),
                      "OPTION-TYPE-PROFILE"),
    "borrowed-match": (END + main_of(
        "let o = try_heap_array<u8>(usize(3));",
        "loan_read(o) { |r| match r { None => { unit }, Some(a) => { unit }, } };",
        "end(o);"), "SUM-BORROWED-MATCH-PROFILE"),
    "loop-parameter": (main_of(A, "let b = loop (x = a) { break x; };", "release_heap(b);"),
                       "HEAP-ARRAY-LOOP-PARAMETER"),
    "loop-struct": (TEXT + main_of(A, PACK, "let z = loop (x = t) { break x; };",
                                   "let Text { data, used } = z;", "release_heap(data);"),
                    "HEAP-ARRAY-LOOP-PARAMETER"),
    "array-of": (f"fn f(x: Array<{HEAP},1>) -> unit {{ unit }}\n" + UNIT,
                 "ARRAY-ELEMENT-LAYOUT"),
    "generic": ("struct Octet<T> { marker: u8, value: T }\n"
                f"fn f(b: Octet<{HEAP}>) -> unit {{ unit }}\n" + UNIT, "NOMINAL-ARGUMENT-PROFILE"),
    "beside-owner": (f"struct X {{ a: Allocation, h: {HEAP} }}\n" + UNIT, "PRODUCT-MEMBER-TYPE"),
    "allocated-heap": (main_of(f"match try_allocate_one<{HEAP}>() {{", *GRANT),
                       "ALLOCATED-TARGET-PROFILE"),
    "allocated-struct": (TEXT + main_of("match try_allocate_one<Text>() {", *GRANT),
                         "ALLOCATED-TARGET-PROFILE"),
    "pointer-type": (TEXT + "fn f(p: ptr<Text>) -> unit { unit }\n" + UNIT, "HEAP-ARRAY-TARGET"),
    "pointer-struct": (TEXT + main_of(A, PACK, "let p = loan_read(t) { |r| ptr_from_ref(r) };",
                                      OPEN, "release_heap(data);"), "HEAP-ARRAY-TARGET"),
    "pointer-array": (main_of(A, "let p = loan_read(a) { |r| ptr_from_ref(r) };",
                              "release_heap(a);"), "SPAN-POINTER-DEFERRED"),
    "pointer-element": (main_of(
        A, "let p = loan_read(a) { |r| ptr_from_ref(element(array_span(r), usize(0))) };",
        "release_heap(a);"), "P7-SINGULAR-REF-PRECISION"),
    "release-other": (main_of("release_heap(u8(1));"), "HEAP-ARRAY-REQUIRED"),
    "element-heap": (main_of(take("a", HEAP, "usize(3)"), "release_heap(a);"), KIND),
    "element-option": (main_of(take("a", "Option<u8>", "usize(3)"), "release_heap(a);"), KIND),
    "element-unit": (main_of(take("a", "unit", "usize(3)"), "release_heap(a);"), KIND),
    "element-owner": (TEXT + main_of(take("a", "Text", "usize(3)"), "release_heap(a);"), KIND),
    "length-type": (main_of(take("a", "u8", "u32(3)"), "release_heap(a);"), "SPAN-INDEX-TYPE"),
    # One owner, one release, on every path.
    "unused-result": (main_of("try_heap_array<u8>(usize(3));"), "P5-DISCARDABLE-REQUIRED"),
    "wildcard": (main_of("match try_heap_array<u8>(usize(3)) {",
                         "    None => { unit }, Some(_) => { unit },", "};"),
                 "P6-PAYLOAD-DISCARD"),
    "one-arm": (f"fn f(a: {HEAP}, c: bool) -> unit {{ if (c) {{ release_heap(a) }} else {{ unit }} }}\n"
                + UNIT, RUN["ARMS"]),
    "both-return-none": (f"""fn f(c: bool, a: {HEAP}) -> Option<{HEAP}> {{
    if (c) {{ return Option<{HEAP}>::Some(a); }} else {{ return {NONE}; }}
}}
""" + UNIT, "P5-SCOPE-OBLIGATION"),
    "early-return": (f"""fn f(a: {HEAP}, c: bool) -> unit {{
    if (c) {{ return unit; }} else {{ unit }};
    release_heap(a)
}}
""" + UNIT, SCOPE),
    "loop-release": (main_of(A, "loop (i = usize(0)) {",
                             "    if (i < usize(4)) { release_heap(a); continue(i + usize(1)); }",
                             "    else { break unit; }", "};"), "P14-CONTINUE-AVAILABILITY"),
    "after-pack": (TEXT + main_of(A, PACK, "release_heap(a);", OPEN, "release_heap(data);"),
                   USED),
    "after-open": (TEXT + main_of(A, PACK, OPEN, "release_heap(data);", "let k = t@used;"),
                   "FIELD-STALE-BASE"),
    # A part never outlives its array.
    "span-leaves": (main_of(A, "let s = loan_read(a) { |r| array_span(r) };",
                            "release_heap(a);"), "P8-EXIT-DEPENDENCY"),
    "release-lent": (main_of(A, "loan_read(a) { |r| let s = array_span(r); release_heap(a);",
                             "    let n = len(s); unit };"), LENT),
    "open-lent": (TEXT + main_of(A, PACK, "loan_read(t) { |r| " + OPEN + " release_heap(data) };"),
                  LENT),
    "move-field-lent": (TEXT + "fn end(t: Text) -> unit { " + OPEN + " release_heap(data) }\n"
                        + main_of(A, PACK, "loan_read(t@data) { |r| end(t) };"), LENT),
    # A length belongs to one array.
    "sibling-length": ("""struct Two { a: HeapArray<u8>, b: HeapArray<u8> }
fn f(t: ref<read,Two>, i: usize) -> u8 {
    let x = array_span(t@a);
    let y = array_span(t@b);
    if (i < len(x)) { read(element(y, i)) } else { u8(0) }
}
""" + UNIT, ELEMENT),
    "no-elements": (main_of(
        take("a", "u8", "usize(0)"),
        "let x = loan_read(a) { |r| read(element(array_span(r), usize(0))) };",
        "release_heap(a);"), ELEMENT),
    "wrapped-request": (main_of(
        take("a", "u64", "usize(18446744073709551615)"),
        "let x = loan_read(a) { |r| let s = array_span(r); read(element(s, len(s))) };",
        "release_heap(a);"), ELEMENT),
    "past-subspan": (main_of(
        A, "let n = loan_read(a) { |r| len(subspan(array_span(r), usize(2), usize(2))) };",
        "release_heap(a);"), SUBSPAN),
}


def joined():
    """The length that one path chose says nothing about the other path."""
    trial = {"n": "try_heap_array<u8>(n)", "m": "try_heap_array<u8>(m)", "-": NONE}
    for first, second in ("nm", "mn", "n-", "-m"):
        one, two = trial[first], trial[second]
        for form, choose in (
                ("if", f"if (c) {{ {one} }} else {{ {two} }}"),
                ("return", f"if (c) {{ return {one}; }} else {{ unit }}; {two}"),
                ("both", f"if (c) {{ return {one}; }} else {{ return {two}; }}")):
            for known in "nm":
                if known in (first, second) and "-" in (first, second):
                    continue
                yield f"joined-{first}{second}-{form}-{known}", f"""\
fn pick(c: bool, n: usize, m: usize) -> Option<{HEAP}> {{ {choose} }}
fn use(c: bool, n: usize, m: usize, i: usize) -> unit {{
    match pick(c, n, m) {{
        None => {{ unit }},
        Some(a) => {{
            let x = loan_read(a) {{ |r| let s = array_span(r);
                if (i < {known}) {{ read(element(s, i)) }} else {{ u8(0) }} }};
            release_heap(a)
        }},
    }}
}}
""" + UNIT


def looped():
    """One length before, inside and after a loop: a right use and its wrong twin."""
    def program(body):
        calls = " ".join(f"f(usize({n}), usize({k}));" for n, k in ((0, 0), (3, 1), (2, 5), (4, 4)))
        return (f"fn see(x: u8) -> unit {{ unit }}\nfn f(n: usize, k: usize) -> unit {{\n"
                + take("a", "u8", "n") + f"\n{body}\n}}\n" + main_of(calls))

    def walk(limit, body):
        return (f"loop (i = usize(0)) {{ if (i < {limit}) {{ {body} continue(i + usize(1)); }} "
                "else { break unit; } };")
    first = walk("n", "store(element(s, i), u8(1));")
    after = "if (k < {}) {{ see(read(element(s, k))) }} else {{ unit }}"
    write = "loan_write(a) {{ |w| let s = array_span(w); {} }}; release_heap(a);"
    yield "before-inside", *(program(write.format(
        "let e = len(s); " + walk(limit, "store(element(s, i), u8(1));") + " unit"))
        for limit in ("e", "k"))
    yield "inside-after", *(program(write.format(first + after.format(limit)))
                            for limit in ("n", "usize(9)"))
    yield "after-loan", *(program(
        write.format(first + " unit").replace("release_heap(a);", "")
        + f" loan_read(a) {{ |r| let s = array_span(r); {after.format(limit)} }}; release_heap(a);")
        for limit in ("n", "usize(9)"))
    found = ("let at = loan_read(a) {{ |r| let s = array_span(r); loop (i = usize(0)) {{ "
             "if (i < len(s)) {{ if (read(element(s, i)) == u8(1)) {{ break i; }} else {{ unit }}; "
             "continue(i + usize(1)); }} else {{ break i; }} }} }}; "
             "loan_read(a) {{ |r| let s = array_span(r); {} }}; release_heap(a);")
    yield "found", program(found.format(
        "if (at < len(s)) { see(read(element(s, at))) } else { unit }")), program(
            found.format("see(read(element(s, at)))"))
    # A loop in the arm of a failure; the other buffer is still held there.
    failed = ("let b = match try_heap_array<u8>(k) {{ None => {{ "
              "loan_write(a) {{ |w| let s = array_span(w); {} unit }}; release_heap(a); return unit; }}, "
              "Some(x) => {{ x }}, }}; release_heap(a); release_heap(b);")
    yield "failure-arm", *(program(failed.format(walk(limit, "store(element(s, i), u8(1));")))
                           for limit in "nk")
    # The two lengths after a loop over the other one.
    two = ("let b = match try_heap_array<u8>(k) {{ None => {{ release_heap(a); return unit; }}, "
           "Some(x) => {{ x }}, }}; loan_write(a) {{ |w| let s = array_span(w); " + first.replace(
               "{", "{{").replace("}", "}}") + " unit }}; loan_write(b) {{ |w| let s = array_span(w); "
           "{} unit }}; release_heap(a); release_heap(b);")
    yield "other-buffer", *(program(two.format(walk(limit, "store(element(s, i), u8(2));")))
                            for limit in "kn")


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2507-forms-") as temporary:
        work = Path(temporary)

        def path(name, text):
            file = work / f"{name}.nl"
            file.write_text(text)
            return file

        # None as the trace: every allocation has its one release.
        for name, text in ACCEPTED.items():
            observed(work, compiler, host, sanitizer, path(name, text),
                     dict.fromkeys(range(5)))
        for name, right, _ in looped():
            observed(work, compiler, host, sanitizer, path(f"loop-{name}", right),
                     dict.fromkeys(range(6)))
        for name in ("inflate_dictionary", "bi_flush"):
            observed(work, compiler, host, sanitizer, HERE / f"{name}.nl",
                     dict.fromkeys((0, 1, 5)))
        refused = [(name, *value) for name, value in REFUSED.items()]
        refused += [(name, text, ELEMENT) for name, text in joined()]
        refused += [(f"loop-{name}", wrong, ELEMENT) for name, _, wrong in looped()]
        for name, text, code in refused:
            result = SUPPORT["run"](compiler, "--check", path(name, text))
            assert result.returncode, (name, "accepted")
            assert b"error(internal)" not in result.stderr, (name, result.stderr)
            assert f"[{code}]".encode() in result.stderr, (name, code, result.stderr)


if __name__ == "__main__":
    main(*sys.argv[1:])
