"""Check sums and Options that carry an owner through a failure.

`contracts` writes each contract in every way of forms.py, and breaks each one.
`places` holds the example of the specification, joins of different owners, and
the places that section 26.26a leaves out.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402


HERE = Path(__file__).resolve().parent
FORMS = runpy.run_path(str(HERE / "forms.py"))
HEAPS = runpy.run_path(str(HERE.parent / "p2507" / "run.py"))
SUPPORT, observed = HEAPS["SUPPORT"], HEAPS["observed"]
HEAP, PACK, EMPTY, take, SCOPE, USED, ARMS, DISCARD = (
    FORMS[name] for name in ("HEAP", "PACK", "EMPTY", "take", "SCOPE", "USED", "ARMS", "DISCARD"))
LOAN, ELEMENT = "HEAP-ARRAY-TARGET", HEAPS["ELEMENT"]
CALLS = "fn main() -> unit { go(true); go(false) }\n"

SPEC = """struct Unsent { data: HeapArray<u8>, code: i32 }
sum Sent { Done(usize), Refused(Unsent), }

fn send(d: HeapArray<u8>, ready: bool) -> Sent {
    if (ready) {
        let n = loan_read(d) { |r| len(array_span(r)) };
        release_heap(d);
        Sent::Done(n)
    } else {
        Sent::Refused(Unsent { data: d, code: i32(11) })
    }
}

fn send_or_drop(d: HeapArray<u8>, ready: bool) -> bool {
    match send(d, ready) {
        Done(n) => { true },
        Refused(u) => {
            let Unsent { data, code } = u;
            release_heap(data);
            false
        },
    }
}
"""
SUM = PACK + f"""sum Either {{ Left({HEAP}), Right({HEAP}), Both(Pair), Count(u32), Bare, }}
struct Pair {{ x: {HEAP}, y: {HEAP} }}
fn size(a: {HEAP}) -> u32 {{
    let n = loan_read(a) {{ |r| len(array_span(r)) }};
    release_heap(a);
    if (n == usize(3)) {{ u32(3) }} else {{ if (n == usize(5)) {{ u32(5) }} else {{ u32(0) }} }}
}}
fn end(e: Either) -> u32 {{
    match e {{
        Left(a) => {{ size(a) }},
        Right(a) => {{ let n = size(a); n * u32(10) }},
        Both(p) => {{ let Pair {{ x, y }} = p; let n = size(y); let m = size(x); let t = n * u32(10); t + m }},
        Count(n) => {{ n }},
        Bare => {{ u32(0) }},
    }}
}}
"""
FIVE = take("b", "release_heap(a); ").replace("usize(3)", "usize(5)")
TWO = f"    {take('a')}\n    {FIVE}\n"
FIVE_ALONE = take("b").replace("usize(3)", "usize(5)")


def go(body, more=""):
    return SUM + more + f"fn go(c: bool) -> unit {{\n{TWO}    {body}\n}}\n" + CALLS


def once(body):
    return SUM + f"fn go(c: bool) -> unit {{\n    {take('a')}\n    {body}\n}}\n" + CALLS


A, B, C, D = "A1:3x1", "A2:5x1", "A3:3x1", "A4:5x1"
# name: (program, {the allocation that fails: allocations and releases})
RUNS = {
    "specification": (SPEC + f"""fn go(c: bool) -> unit {{
    {take('d')}
    let sent = send_or_drop(d, c);
    if (c) {{ assert(sent) }} else {{ if (sent) {{ assert(false) }} else {{ unit }} }}
}}
""" + CALLS, {0: "A1:3x1 F1 A2:3x1 F2", 1: "N1:3x1 A2:3x1 F2", 2: "A1:3x1 F1 N2:3x1"}),
    # Each arm keeps the other array, in another variant.
    "two-owners": (go("""let e = if (c) { release_heap(b); Either::Left(a) }
        else { release_heap(a); Either::Right(b) };
    let n = end(e);
    if (c) { assert(n == u32(3)) } else { assert(n == u32(50)) }"""),
                   {0: f"{A} {B} F2 F1 {C} {D} F3 F4", 2: f"{A} N2:5x1 F1 {C} {D} F3 F4"}),
    "pair-or-none": (go("""let e = if (c) { Either::Both(Pair { x: a, y: b }) }
        else { release_heap(b); release_heap(a); Either::Bare };
    let n = end(e);
    if (c) { assert(n == u32(53)) } else { assert(n == u32(0)) }"""),
                     {0: f"{A} {B} F2 F1 {C} {D} F4 F3"}),
    # The answer moves through a block, a match result and a second sum.
    "moved": (go("""let e = { let i = Either::Left(a); i };
    let f = match e {
        Left(x) => { if (c) { Either::Right(x) } else { release_heap(x); Either::Count(u32(8)) } },
        Right(x) => { Either::Left(x) }, Both(p) => { Either::Both(p) },
        Count(n) => { Either::Count(n) }, Bare => { Either::Bare },
    };
    release_heap(b);
    let n = end(f);
    if (c) { assert(n == u32(30)) } else { assert(n == u32(8)) }"""),
              {0: f"{A} {B} F2 F1 {C} {D} F3 F4"}),
    # A function that only returns, also before a later local exists.
    "returns-only": (go("""let e = pick(a, c);
    release_heap(b);
    let n = end(e);
    if (c) { assert(n == u32(5)) } else { assert(n == u32(30)) }""",
                        f"""fn pick(a: {HEAP}, c: bool) -> Either {{
    let b = match try_heap_array<u8>(usize(5)) {{
        None => {{ return Either::Left(a); }}, Some(got) => {{ got }}, }};
    if (c) {{ release_heap(a); return Either::Left(b); }}
    else {{ release_heap(b); return Either::Right(a); }}
}}
"""), {0: f"{A} {B} A3:5x1 F1 F2 F3 A4:3x1 A5:5x1 A6:5x1 F6 F5 F4"}),
    # The length is still known in the arm that the answer has.
    "known-length": (once("""let o = Option<HeapArray<u8>>::Some(a);
    match o {
        None => { unit },
        Some(k) => { loan_write(k) { |r| store(element(array_span(r), usize(2)), u8(1)) };
                     release_heap(k) },
    }"""), {0: "A1:3x1 F1 A2:3x1 F2"}),
}

JOINED = """let e = if (c) { release_heap(b); Either::Left(a) } else { release_heap(a); Either::Left(b) };
    match e { Left(k) => { let v = loan_read(k) { |r| read(element(array_span(r), usize(%s))) };
        release_heap(k) }, Right(k) => { release_heap(k) },
        Both(p) => { let Pair { x, y } = p; release_heap(x); release_heap(y) },
        Count(n) => { unit }, Bare => { unit }, }"""
# name: (program, the check that refuses it)
REFUSED = {
    "specification-leak": (SPEC.replace("            release_heap(data);\n", "") + EMPTY, SCOPE),
    "specification-again": (SPEC.replace("{ true }", "{ release_heap(d); true }") + EMPTY, USED),
    # An exit in the middle of a constructor, with one part already taken.
    "constructor-exit": (go("""let e = Either::Both(Pair { x: a,
        y: if (c) { release_heap(b); return unit; } else { b } });
    let n = end(e); unit"""), "P5-OPERAND-OBLIGATION"),
    "known-bare": (SUM + "fn go(c: bool) -> unit { let e = Either::Bare; unit }\n" + CALLS, SCOPE),
    "unused-answer": (once("Either::Left(a); unit"), "P5-DISCARDABLE-REQUIRED"),
    "joined-length": (go(JOINED % 3), ELEMENT),
    "returns-only-leak": (go("end(pick(a, c)); release_heap(b)", f"""fn pick(a: {HEAP}, c: bool) -> Either {{
    {FIVE_ALONE.replace('return unit', 'return Either::Left(a)')}
    if (c) {{ release_heap(a); return Either::Bare; }}
    else {{ release_heap(b); return Either::Right(a); }}
}}
"""), SCOPE),
    "lent": (once("loan_read(a) { |r| let e = Either::Left(a); let n = end(e); unit }"),
             "P3-REF-CONFLICT"),
}


def places(owner, make, text, bare, full, free):
    """The places that a sum with an owner does not have."""
    local = f"let o = {text}::{full}({make}); "
    end = "finish(o)"
    finish = (f"fn finish(o: {text}) -> unit {{ match o {{ {bare} => {{ unit }}, "
              f"{full}(k) => {{ {free}(k) }}, }} }}\n")
    none = f"{text}::{bare}"
    bodies = {
        "read-loan": (f"loan_read(o) {{ |r| unit }}; {end}", LOAN),
        "write-loan": (f"loan_write(o) {{ |r| unit }}; {end}", LOAN),
        "borrowed-match": (f"loan_read(o) {{ |r| match r {{ {bare} => {{ unit }}, "
                           f"{full}(_) => {{ unit }}, }} }}; {end}", LOAN),
        "replace": (f"let p = loan_write(o) {{ |r| replace(r, {none}) }}; finish(p); {end}", LOAN),
        "store": (f"loan_write(o) {{ |r| store(r, {none}) }}; {end}", LOAN),
        "swap": (f"let p = {none}; loan_write(o) {{ |r| loan_write(p) {{ |q| swap(r, q) }} }}; "
                 f"finish(p); {end}", LOAN),
        "loop-parameter": ("let p = loop (x = o) { break x; }; finish(p)",
                           "HEAP-ARRAY-LOOP-PARAMETER"),
    }
    for name, (body, code) in bodies.items():
        yield name, finish + f"fn go(c: bool) -> unit {{ {take('a')} {local}{body} }}\n" + CALLS, code
    formals = {
        "ref-formal": (f"ref<read,{text}>", LOAN),
        "pointer": (f"ptr<{text}>", LOAN),
        "array": (f"Array<{text},1>", "ARRAY-ELEMENT-LAYOUT"),
        "option": (f"Option<{text}>", "OPTION-TYPE-PROFILE"),
        "result": (f"Result<{owner},u8>", "RESULT-TYPE-PROFILE"),
        "error": (f"Result<u8,{owner}>", "RESULT-TYPE-PROFILE"),
    }
    for name, (formal, code) in formals.items():
        yield name, f"fn f(x: {formal}) -> unit {{ unit }}\n" + EMPTY, code
    yield "field", f"struct Outer {{ o: {text} }}\n" + EMPTY, "PRODUCT-MEMBER-TYPE"
    yield "nested", f"sum Outer {{ None, One({text}), }}\n" + EMPTY, "SUM-PAYLOAD-PROFILE"
    for authority in ("Allocation", "Storage", "LifetimeDomain"):
        yield (f"beside-{authority}", f"sum Mixed {{ One({owner}), Two({authority}), }}\n" + EMPTY,
               "SUM-PAYLOAD-PROFILE")
        yield (f"with-{authority}",
               f"struct Mixed {{ h: {HEAP}, a: {authority} }}\n"
               "fn f(x: Option<Mixed>) -> unit { unit }\n" + EMPTY, "PRODUCT-MEMBER-TYPE")


def main(compiler, host, sanitizer, part):
    with TemporaryDirectory(prefix="p2533-") as temporary:
        work = Path(temporary)

        def runs(name, text, traces):
            path = work / f"{name}.nl"
            path.write_text(text)
            observed(work, compiler, host, sanitizer, path, traces)

        def refused(name, text, *codes):
            path = work / "refused.nl"
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode == 3, (name, result)
            assert any(f"[{code}]".encode() in result.stderr for code in codes), (
                name, codes, result.stderr)

        def contracts(index):
            mine = turns()
            for number, cell in enumerate(FORMS["CELLS"]):
                if number % 2 != index or not mine():
                    continue
                form = FORMS["Form"](cell)
                name, text = "-".join(cell), form.program()
                # Every seventh of these cells runs, and each one is written as C.
                if number // 2 % 7 == 0:
                    runs(name, text, FORMS["TRACES"][form.contract])
                else:
                    path = work / "form.nl"
                    path.write_text(text)
                    assert SUPPORT["success"](compiler, path), name
                for main_text in (FORMS["MAIN"], EMPTY):
                    path = work / "form.nl"
                    path.write_text(text.replace(FORMS["MAIN"], main_text))
                    SUPPORT["success"](compiler, "--check", path)
                    if number // 2 % 3 == 0:
                        for label, broken, codes in form.broken():
                            refused(f"{name}-{label}", broken.replace(FORMS["MAIN"], main_text),
                                    *codes)

        if part != "places":
            contracts(int(part))
            return
        for name, (text, traces) in RUNS.items():
            runs(name, text, traces)
        for name, (text, code) in REFUSED.items():
            refused(name, text, code)
        for owner, make, free in ((HEAP, "a", "release_heap"), ("Pack", "wrap(a)", "free_pack")):
            sums = (("", f"Option<{owner}>", "None", "Some"),
                    (f"sum Own {{ Bare, With({owner}), }}\n", "Own", "Bare", "With"))
            for declared, text, bare, full in sums:
                for name, program, code in places(owner, make, text, bare, full, free):
                    refused(f"{text}-{name}", PACK + declared + program, code)


if __name__ == "__main__":
    main(*sys.argv[1:])
