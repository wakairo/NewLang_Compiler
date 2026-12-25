"""Check heap arrays: a length chosen at run time, one owner, one release.

Every program that runs is paired with programs that break one thing. Those
must stop at the check that the thing belongs to. The allocator is observed,
so each run also has an exact order of allocations and releases, for success
and for a failure at each allocation.
"""

import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACE = HERE / "trace.c"
ELEMENT = "SPAN-ELEMENT-BOUNDS"
SUBSPAN = "SPAN-SUBSPAN-BOUNDS"
SCOPE = "P5-SCOPE-OBLIGATION"
USED = "P3-USE-AFTER-CONSUME"
LENT = "P3-REF-CONFLICT"
ARMS = "P6-AVAILABILITY-JOIN"
EXCHANGE = "HEAP-ARRAY-EXCHANGE"


def main_of(*lines):
    return "fn main() -> unit {\n" + "".join(f"    {line}\n" for line in lines) + "    unit\n}\n"


def take(name, element, length, undo=""):
    return (f"let {name} = match try_heap_array<{element}>({length}) "
            f"{{ None => {{ {undo}return unit; }}, Some(got) => {{ got }}, }};")


SUM = """fn total(s: span<read,u8>) -> u32 {
    loop (i = usize(0), t = u32(0)) {
        if (i < len(s)) {
            let v = u32(read(element(s, i)));
            let low = t % u32(65536);
            continue(i + usize(1), low + v);
        } else { break t; }
    }
}
fn fill(s: span<write,u8>, v: u8) -> unit {
    loop (i = usize(0)) {
        if (i < len(s)) { store(element(s, i), v); continue(i + usize(1)); } else { return unit; }
    }
}
"""


def sized(n):
    """Zero after the allocation, then every element written and read."""
    return SUM + main_of(
        take("a", "u8", f"usize({n})"),
        "let zero = loan_read(a) { |r| total(array_span(r)) };",
        "assert(zero == u32(0));",
        "loan_write(a) { |w| fill(array_span(w), u8(3)) };",
        "let all = loan_read(a) { |r| let s = array_span(r); let k = len(s); "
        f"assert(k == usize({n})); total(s) }};",
        f"assert(all == u32({3 * n}));",
        "release_heap(a);")


TWO = """fn use(n: usize, m: usize, i: usize) -> unit {
    """ + take("a", "u8", "n") + "\n    " + take("b", "u32", "m", "release_heap(a); ") + """
    loan_write(b) { |w| let s = array_span(w); if (i < m) { store(element(s, i), u32(9)) } else { unit } };
    let x = loan_read(a) { |r| let s = array_span(r); if (i < n) { read(element(s, i)) } else { u8(5) } };
    let y = loan_read(b) { |r| let s = array_span(r); if (i < m) { read(element(s, i)) } else { u32(6) } };
    release_heap(b);
    release_heap(a);
    if (i < n) { assert(x == u8(0)) } else { assert(x == u8(5)) };
    if (i < m) { assert(y == u32(9)) } else { assert(y == u32(6)) }
}
""" + main_of("use(usize(4), usize(2), usize(1));", "use(usize(4), usize(2), usize(3));",
              "use(usize(0), usize(2), usize(0));")

TEXT = """struct Text { data: HeapArray<u8>, used: usize }
fn open(n: usize) -> Option<HeapArray<u8>> { try_heap_array<u8>(n) }
fn put(t: ref<write,Text>, x: u8) -> bool {
    let u = read(t@used);
    let s = array_span(t@data);
    if (u < len(s)) { store(element(s, u), x); store(t@used, u + usize(1)); true } else { false }
}
fn at(t: ref<read,Text>, i: usize) -> u8 {
    let s = array_span(t@data);
    if (i < read(t@used)) { if (i < len(s)) { read(element(s, i)) } else { u8(0) } } else { u8(0) }
}
fn moved(t: Text) -> Text { t }
fn close(t: Text) -> unit { let Text { data, used } = t; release_heap(data) }
""" + main_of(
    "let a = match open(usize(2)) { None => { return unit; }, Some(got) => { got }, };",
    "let t = Text { data: a, used: usize(0) };",
    "let p = loan_write(t) { |w| put(w, u8(7)) };",
    "let q = loan_write(t) { |w| put(w, u8(8)) };",
    "let r = loan_write(t) { |w| put(w, u8(9)) };",
    "assert(p); assert(q);",
    "if (r) { assert(usize(1) == usize(0)) } else { unit };",
    "let u = t@used;",
    "assert(u == usize(2));",
    "let z = moved(t);",
    "let x = loan_read(z) { |r| at(r, usize(1)) };",
    "assert(x == u8(8));",
    "close(z);")

# name: (program, traces by failing allocation, ((label, old, new, code), ...))
CASES = {
    "empty": (sized(0), {0: ""}, (
        ("leak", "release_heap(a);", "", SCOPE),
        ("twice", "release_heap(a);", "release_heap(a); release_heap(a);", USED))),
    "one": (sized(1), {0: "A1:1x1 F1", 1: "N1:1x1"}, ()),
    "some": (sized(300), {0: "A1:300x1 F1", 1: "N1:300x1"}, (
        ("bound", "if (i < len(s)) {\n", "if (i <= len(s)) {\n", ELEMENT),
        ("lent", "|w| fill(array_span(w), u8(3))", "|w| release_heap(a)", LENT))),
    "large": (sized(20000), {0: "A1:20000x1 F1"}, ()),
    "two": (TWO, {0: "A1:4x1 A2:2x4 F2 F1 A3:4x1 A4:2x4 F4 F3 A5:2x4 F5",
                  1: "N1:4x1 A2:4x1 A3:2x4 F3 F2 A4:2x4 F4",
                  2: "A1:4x1 N2:2x4 F1 A3:4x1 A4:2x4 F4 F3 A5:2x4 F5"}, (
        ("other-length", "if (i < n) { read(element(s, i)) } else { u8(5) }",
         "if (i < m) { read(element(s, i)) } else { u8(5) }", ELEMENT),
        ("kept-by-failure", "None => { release_heap(a); return", "None => { return", SCOPE),
        ("left", "    release_heap(b);\n    release_heap(a);", "    release_heap(b);", SCOPE),
        ("crossed", "    release_heap(b);\n    release_heap(a);",
         "    release_heap(b);\n    release_heap(b);", USED))),
    "text": (TEXT, {0: "A1:2x1 F1", 1: "N1:2x1"}, (
        ("room", "if (u < len(s))", "if (u <= len(s))", ELEMENT),
        ("read-only", "fn put(t: ref<write,Text>", "fn put(t: ref<read,Text>", "P3-WRITE-REF-REQUIRED"),
        ("dropped", "= t; release_heap(data) }", "= t; unit }", SCOPE),
        ("after-move", "let z = moved(t);", "let z = moved(t); close(t);", USED),
        ("used-only", "if (i < len(s)) { read(element(s, i)) } else { u8(0) }",
         "read(element(s, i))", ELEMENT),
    )),
}

# The size of every element type, and a write and a read of one element.
KINDS = {
    "u16": ("u16(3)", 2), "u32": ("u32(3)", 4), "u64": ("u64(3)", 8), "i8": ("i8(-3)", 1),
    "i64": ("i64(-3)", 8), "usize": ("usize(3)", 8), "bool": ("true", 1),
}


# The largest request that reaches the allocator, and larger ones that do not.
LIMIT = 2**63 - 1
REQUESTS = {
    ("u8", LIMIT): f"N1:{LIMIT}x1",
    ("u8", LIMIT + 1): "",
    ("u32", LIMIT // 4): f"N1:{LIMIT // 4}x4",
    ("u32", LIMIT // 4 + 1): "",
    ("u32", 2**62 + 1): "",
    ("Array<u16,3>", LIMIT // 6): f"N1:{LIMIT // 6}x6",
    ("Array<u16,3>", LIMIT // 6 + 1): "",
    ("u64", 2**64 - 1): "",
}


def request(element, length):
    """A length that the compiler does not know where the request is made."""
    return f"""fn ask(n: usize) -> bool {{
    match try_heap_array<{element}>(n) {{
        None => {{ true }},
        Some(a) => {{ release_heap(a); false }},
    }}
}}
""" + main_of(f"let none = ask(usize({length}));", "assert(none);")


def kind(name, value):
    check = "assert(v);" if name == "bool" else f"assert(v == {value});"
    return main_of(
        take("a", name, "usize(3)"),
        f"loan_write(a) {{ |w| let s = array_span(w); if (usize(2) < len(s)) {{ store(element(s, usize(2)), {value}) }} else {{ unit }} }};",
        f"let v = loan_read(a) {{ |r| let s = array_span(r); if (usize(2) < len(s)) {{ read(element(s, usize(2))) }} else {{ {value} }} }};",
        "release_heap(a);", check)


def observed(work, compiler, host, sanitizer, source, traces):
    success = SUPPORT["success"]
    assert not success(compiler, "--check", source)
    output = work / f"{source.stem}.c"
    output.write_bytes(success(compiler, source))
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    for opt in ("-O0", "-O2"):
        binary = work / f"{source.stem}{opt}"
        success(host, *SUPPORT["STRICT"], *flags, opt, output, TRACE,
                "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
        for refused, expected in traces.items():
            result = subprocess.run([binary], capture_output=True, text=True, timeout=30,
                                    env=dict(os.environ, P2507_FAIL=str(refused)))
            assert result.returncode == 0 and not result.stderr, (source.stem, opt, refused, result)
            trace = result.stdout.split()
            names = [[word[1:].split(":")[0] for word in trace if word[0] == kind]
                     for kind in "AF"]
            assert sorted(names[0]) == sorted(names[1]), (source.stem, opt, refused, trace)
            assert expected is None or trace == expected.split(), (
                source.stem, opt, refused, trace)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2507-") as temporary:
        work = Path(temporary)

        def runs(name, text, traces):
            path = work / f"{name}.nl"
            path.write_text(text)
            observed(work, compiler, host, sanitizer, path, traces)

        def refused(name, text, code):
            path = work / f"{name}.nl"
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode, (name, "accepted")
            assert b"error(internal)" not in result.stderr, (name, result.stderr)
            assert f"[{code}]".encode() in result.stderr, (name, code, result.stderr)

        for name, (text, traces, breaks) in CASES.items():
            runs(name, text, traces)
            for label, old, new, code in breaks:
                assert text.count(old) >= 1, (name, label)
                refused(f"{name}-{label}", text.replace(old, new), code)
        for name, (value, size) in KINDS.items():
            runs(f"kind-{name}", kind(name, value), {0: f"A1:3x{size} F1"})
        for index, ((element, length), trace) in enumerate(REQUESTS.items()):
            runs(f"request-{index}", request(element, length), {0: trace})


if __name__ == "__main__":
    main(*sys.argv[1:])
