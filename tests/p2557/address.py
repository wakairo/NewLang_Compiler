"""addr(p) observes an address in any function and for any pointee, and only as an opaque value (#2557, section 9.1).

usage: address.py NEWLANGC CC SANITIZER

A good program asserts what the addresses of distinct and of the same live objects are. A bad one takes the
address for a number, for a pointer or for a proof, and is refused."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
# A source that compares a value with itself gives such C, whatever the type is.
FLAGS = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-Wno-unused", "-Wno-tautological-compare"]
if sanitizer != "none":
    FLAGS += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
IDLE = "fn main() -> unit { unit }\n"
SAME = "fn same(p: ptr<@>, q: ptr<@>) -> bool { addr(p) == addr(q) }\n"
TYPES = """struct Pair { x: u32, y: u8 }
struct Seen { n: u8, at: addr, m: u8 }
sum May { No, At(addr) }
"""


def two(kind, value, declarations=""):
    """Two live objects of one type, and what every form says about their addresses."""
    return declarations + SAME.replace("@", kind) + f"""fn main() -> unit {{
    let x = {value};
    let y = {value};
    let p = loan_read(x) {{ |r| ptr_from_ref(r) }};
    let q = loan_read(y) {{ |r| ptr_from_ref(r) }};
    let a = addr(p);
    let b = addr(q);
    assert(a == a);
    assert(a != b);
    let once = same(p, p);
    assert(once);
    let twice = same(p, q);
    if (twice) {{ assert(false); }} else {{ unit }};
    unit
}}
"""


def seen(before, check, more=""):
    """`a` and `b` are the addresses of two live objects."""
    return TYPES + more + f"""fn main() -> unit {{
    let x = u32(1);
    let y = Pair {{ x: u32(1), y: u8(2) }};
    let p = loan_read(x) {{ |r| ptr_from_ref(r) }};
    let q = loan_read(y) {{ |r| ptr_from_ref(r) }};
    let a = addr(p);
    let b = addr(q);
    {before}
    {check}
    unit
}}
"""


GOOD = {
    **{f"two of {kind}": two(kind, value) for kind, value in
       {"u8": "u8(1)", "u32": "u32(1)", "i64": "i64(1)", "usize": "usize(1)", "m16": "m16(1)"}.items()},
    "two structs": two("Pair", "Pair { x: u32(1), y: u8(2) }", "struct Pair { x: u32, y: u8 }\n"),
    "field": seen("let s = Seen { n: u8(1), at: a, m: u8(2) }; let k = s@at; let n = s@m;",
                  "assert(k == a); assert(k != b); assert(n == u8(2));"),
    "field by ref": seen("let s = Seen { n: u8(1), at: b, m: u8(2) }; let k = loan_read(s) { |r| at(r) };", "assert(k == b);",
                         "fn at(s: ref<read,Seen>) -> addr { let t = read(s); t@at }\n"),
    "sum": seen("let k = back(May::At(a), b); let l = back(May::No, b);", "assert(k == a); assert(l == b);",
                "fn back(m: May, d: addr) -> addr { match m { No => { d }, At(v) => { v }, } }\n"),
    "option": seen("let k = back(Option<addr>::Some(a), b); let l = back(Option<addr>::None, b);",
                   "assert(k == a); assert(l == b);",
                   "fn back(m: Option<addr>, d: addr) -> addr { match m { None => { d }, Some(v) => { v }, } }\n"),
    "if": seen("let k = pick(a, b, true); let l = pick(a, b, false);", "assert(k == a); assert(l == b);",
               "fn pick(a: addr, b: addr, c: bool) -> addr { if (c) { a } else { b } }\n"),
    "loop": seen("let k = turn(a, b, usize(3)); let l = turn(a, b, usize(4));", "assert(k == b); assert(l == a);",
                 "fn turn(a: addr, b: addr, n: usize) -> addr {\n"
                 "    loop (i = usize(0), x = a, y = b) { if (i < n) { continue(i + usize(1), y, x); } else { break x; } }\n}\n"),
    "array": seen("let s = Array<addr,3>{a, b, a}; let k = loan_read(s) { |r| count(array_span(r), a) };",
                  "assert(k == usize(2));",
                  "fn count(s: span<read,addr>, a: addr) -> usize {\n"
                  "    loop (i = usize(0), k = usize(0)) {\n"
                  "        if (i < len(s)) { let e = element(s, i); let v = read(e);\n"
                  "            if (v == a) { let top = i + usize(1); if (k < top) { continue(top, k + usize(1)); }\n"
                  "                else { continue(i + usize(1), k); } }\n"
                  "            else { continue(i + usize(1), k); } }\n"
                  "        else { break k; } }\n}\n"),
    "conditions": seen("let k = both(a, b, b); let l = both(a, a, a);", "assert(k); if (l) { assert(false); } else { unit };",
                       "fn both(a: addr, b: addr, c: addr) -> bool { a != b && b == c }\n"),
    "through a block": seen("let k = { let t = addr(p); t };", "assert(k == a);"),
    "through ref": TYPES + "fn work(r: ref<read,u32>, q: ref<read,u32>, a: ref<read,addr>) -> bool {\n"
                   "    let b = read(a); addr(ptr_from_ref(r)) == b && addr(ptr_from_ref(q)) != b }\n" + IDLE,
    "store": "fn work(r: ref<write,addr>, p: ptr<u8>) -> unit { store(r, addr(p)) }\n" + IDLE,
    "link": "struct Node { v: u32, next: Option<ptr<Node>> }\n"
            "fn next_at(n: ref<read,Node>, a: addr) -> bool {\n"
            "    let t = read(n); let o = t@next; match o { None => { false }, Some(p) => { addr(p) == a }, } }\n"
            "fn main() -> unit {\n"
            "    let last = Node { v: u32(1), next: Option<ptr<Node>>::None };\n"
            "    let p = loan_read(last) { |r| ptr_from_ref(r) }; let a = addr(p);\n"
            "    let first = Node { v: u32(2), next: Option<ptr<Node>>::Some(p) };\n"
            "    let k = loan_read(first) { |r| next_at(r, a) }; assert(k);\n"
            "    let l = loan_read(last) { |r| next_at(r, a) }; if (l) { assert(false); } else { unit };\n    unit\n}\n",
    "allocated": "fn work() -> unit { match try_allocate_one<u32>() { None => { unit }, Some(grant) => {\n"
                 "    let OneBacking { allocation: a, raw: r } = grant;\n"
                 "    let slot = into_slot<u32>(r); let life = lifetime_domain();\n"
                 "    let cell = loan_read(life) { |s| initialize(slot, u32(2), s) };\n"
                 "    let one = addr(cell); let two = addr(cell); assert(one == two);\n"
                 "    let taken = loan_exclusive_read(life) { |z| destroy(cell, z) }; finalize_domain(life);\n"
                 "    assert(one == two); deallocate(a, erase_slot<u32>(taken)); unit } } }\n"
                 "fn main() -> unit { work(); }\n",
    "allocated in main": "fn main() -> unit { match try_allocate_one<u32>() { None => { unit }, Some(grant) => {\n"
                 "    let OneBacking { allocation: a, raw: r } = grant;\n"
                 "    let slot = into_slot<u32>(r); let life = lifetime_domain();\n"
                 "    let cell = loan_read(life) { |s| initialize(slot, u32(2), s) };\n"
                 "    let one = addr(cell); let two = addr(cell); assert(one == two);\n"
                 "    let taken = loan_exclusive_read(life) { |z| destroy(cell, z) }; finalize_domain(life);\n"
                 "    deallocate(a, erase_slot<u32>(taken)); unit } } }\n",
}
WORK = "fn work(p: ptr<u32>, q: ptr<u32>, a: addr, b: addr, r: ref<read,u32>, n: usize) -> @ }\n" + IDLE
# name: source, diagnostic
BAD = {
    "of a ref": (WORK.replace("@", "addr { addr(r)"), "ADDR-PTR-TYPE"),
    "of a number": (WORK.replace("@", "addr { addr(n)"), "ADDR-PTR-TYPE"),
    "of an address": (WORK.replace("@", "addr { addr(a)"), "ADDR-PTR-TYPE"),
    "two operands": (WORK.replace("@", "addr { addr(p, q)"), "P3-ARITY"),
    "no operand": (WORK.replace("@", "addr { addr()"), "P3-ARITY"),
    "order": (WORK.replace("@", "bool { a < b"), "USIZE-LESS-THAN-TYPE"),
    "sum of two": (WORK.replace("@", "addr { a + b"), "USIZE-ADDITION-TYPE"),
    "against a number": (WORK.replace("@", "bool { a == n"), "ADDR-COMPARISON-TYPE"),
    "against a pointer": (WORK.replace("@", "bool { a == p"), "ADDR-COMPARISON-TYPE"),
    "pointers": (WORK.replace("@", "bool { p == q"), "USIZE-EQUALITY-TYPE"),
    "to a number": (WORK.replace("@", "usize { usize(a)"), "NUMERIC-CONVERSION-TYPE"),
    "as an index": ("fn work(s: span<read,u8>, a: addr) -> u8 { let e = element(s, a); read(e) }\n" + IDLE, None),
    "as a pointer": (WORK.replace("@", "ptr<u32> { a"), None),
    "read through": (WORK.replace("@", "u32 { loan_read_ptr(a) { |z| read(z) }"), None),
    # Equal addresses say nothing about the objects.
    "equal is no permission": (
        "fn main() -> unit { match try_allocate_one<u32>() { None => { unit }, Some(grant) => {\n"
        "    let OneBacking { allocation: a, raw: r } = grant;\n"
        "    let slot = into_slot<u32>(r); let life = lifetime_domain();\n"
        "    let cell = loan_read(life) { |s| initialize(slot, u32(2), s) }; let old = addr(cell);\n"
        "    let taken = loan_exclusive_read(life) { |z| destroy(cell, z) };\n"
        "    let again = loan_read(life) { |s| initialize(taken, u32(3), s) }; let new = addr(again);\n"
        "    if (old == new) { let v = loan_read(life) { |s| read(ref_from_ptr(read, cell, s)) }; assert(v == u32(3)); } else { unit };\n"
        "    let last = loan_exclusive_read(life) { |z| destroy(again, z) }; finalize_domain(life);\n"
        "    deallocate(a, erase_slot<u32>(last)); unit } } }\n", "P3-STALE-POINTER"),
    "ended": ("fn main() -> unit { let p = { let x = u32(7); loan_read(x) { |r| ptr_from_ref(r) } }; "
              "let a = addr(p); unit }\n", "P3-STALE-POINTER"),
    "from C": ("unchecked extern(c) fn at() -> addr;\n" + IDLE, "EXTERN-RESULT"),
    "into C": ("unchecked extern(c) fn at(a: addr) -> unit;\n" + IDLE, "EXTERN-PARAMETER"),
    "to C": ("export(c) fn at(nonnull r: ref<read,u32>) -> addr { addr(ptr_from_ref(r)) }\n", "EXPORT-RESULT"),
}


def run(*command):
    return subprocess.run([*map(str, command)], capture_output=True, text=True)


def good(name):
    with tempfile.TemporaryDirectory() as root:
        nl, c, exe = Path(root) / "a.nl", Path(root) / "a.c", Path(root) / "a"
        nl.write_text(GOOD[name])
        for command in ([newlangc, "--check", nl], [newlangc, "--emit-c17-to", c, nl], [cc, *FLAGS, "-O2", c, "-o", exe], [exe]):
            done = run(*command)
            if done.returncode:
                return f"{name}: {command[1:2]} {done.returncode}: {done.stderr[:400]}"
    return None


def bad(name):
    text, code = BAD[name]
    with tempfile.TemporaryDirectory() as root:
        nl = Path(root) / "a.nl"
        nl.write_text(text)
        done = run(newlangc, "--check", nl)
    return (None if done.returncode == 3 and f"[{code or ''}" in done.stderr and "syntax" not in done.stderr
            else f"{name}: {done.returncode}: {done.stderr[:300]}")


with ThreadPoolExecutor() as pool:
    failures = [*filter(None, pool.map(good, GOOD)), *filter(None, pool.map(bad, BAD))]
print(*failures, sep="\n")
print(f"{len(GOOD)} programs run, {len(BAD)} refused, {len(failures)} failures")
sys.exit(bool(failures))
