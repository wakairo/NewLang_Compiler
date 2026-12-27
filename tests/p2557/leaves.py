"""An owner that leaves a loop through Break becomes C, and so does a loop inside a loop (#2557).

usage: leaves.py NEWLANGC CC SANITIZER

An owner of each type leaves a loop of each shape. Afterwards it is ended once, in the reverse order of the
beginnings. The twins that forget it or end it twice are refused."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
FLAGS = ["-std=c17", "-Wall", "-Wextra", "-Werror", "-Wno-unused", "-Wl,--wrap=malloc,--wrap=free"]
if sanitizer != "none":
    FLAGS += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
TYPES = """struct Both { allocation: Allocation, raw: Storage }
struct Counted { owner: Allocation, count: usize }
struct Life { life: LifetimeDomain, n: u8 }
struct Lease { region: LifetimeDomain, allotment: Allocation, place: ptr<u8> }
"""
OPEN = "let OneBacking { allocation: a, raw: r } = grant; "
CELL = OPEN + ("let slot = into_slot<u8>(r); let life = lifetime_domain(); "
               "let cell = loan_read(life) { |s| initialize(slot, u8(2), s) }; ")


def close(life, allocation, cell="cell"):
    return (f"let taken = loan_exclusive_read({life}) {{ |z| destroy({cell}, z) }}; finalize_domain({life}); "
            f"deallocate({allocation}, erase_slot<u8>(taken)); ")


# What comes before the loop, the owner, and how the owner m ends after the loop.
OWNERS = {
    "Allocation": (OPEN, "a", "deallocate(m, r);"),
    "Storage": (OPEN, "r", "deallocate(a, m);"),
    "Slot": (OPEN + "let slot = into_slot<u8>(r); ", "slot", "deallocate(a, erase_slot<u8>(m));"),
    "LifetimeDomain": (CELL, "life", close("m", "a")),
    "OneBacking": ("", "grant", "let OneBacking { allocation: a, raw: r } = m; deallocate(a, r);"),
    "struct of both": (OPEN + "let t = Both { allocation: a, raw: r }; ", "t",
                       "let Both { allocation: a2, raw: r2 } = m; deallocate(a2, r2);"),
    "struct and a number": (OPEN + "let t = Counted { owner: a, count: n }; ", "t",
                            "let Counted { owner: a2, count: c } = m; assert(c == n); deallocate(a2, r);"),
    "struct of a lifetime": (CELL + "let t = Life { life: life, n: u8(9) }; ", "t",
                             "let Life { life: life2, n: k } = m; assert(k == u8(9)); "
                             + close("life2", "a")),
    "struct of a lease": (CELL + "let t = Lease { region: life, allotment: a, place: cell }; ", "t",
                          "let Lease { region: life2, allotment: a2, place: cell2 } = m; "
                          + close("life2", "a2", "cell2")),
}
NEXT = "if (i < n) { continue(i + usize(1)); } else { %s }"
SHAPES = {
    "one break": "loop (i = usize(0)) { " + NEXT % "break @;" + " }",
    "only a break": "loop () { break @; }",
    "two breaks": "loop (i = usize(0)) { if (i == usize(2)) { break @; } else { unit }; " + NEXT % "break @;" + " }",
    "through a name": "loop (i = usize(0)) { " + NEXT % "let o = @; break o;" + " }",
    "through a block": "loop (i = usize(0)) { " + NEXT % "break { @ };" + " }",
    "a loop before it": "loop (i = usize(0)) { let k = loop (j = usize(7)) { break j; }; assert(k == usize(7)); "
                        + NEXT % "break @;" + " }",
    "out of two loops": "loop () { let k = loop () { break @; }; break k; }",
    "loop of a loop": "loop () { break loop (i = usize(0)) { break @; }; }",
}
MAIN = "fn main() -> unit { work(usize(0)); work(usize(3)); }\n"


def work(before, loop, after):
    return (TYPES + "fn work(n: usize) -> unit { match try_allocate_one<u8>() { None => { unit }, Some(grant) => { "
            + before + "let m = " + loop + "; " + after + " unit } } }\n" + MAIN)


ONCE = "+1 -1 +2 -2 "
# name: source, trace of the allocations
GOOD = {f"{owner}, {shape}": (work(before, text.replace("@", name), after), ONCE)
        for owner, (before, name, after) in OWNERS.items() for shape, text in SHAPES.items()}
# A Return next to the Break ends the owner itself.
GOOD["return"] = (work(OPEN, "loop (i = usize(0)) { if (i == usize(2)) { deallocate(a, r); return unit; } else { unit }; "
                       + NEXT % "break a;" + " }", "deallocate(m, r);"), ONCE)
GOOD["two owners"] = (work(OPEN, "loop () { break a; }", "match try_allocate_one<u8>() { None => { deallocate(m, r) }, "
                           "Some(second) => { let OneBacking { allocation: a2, raw: r2 } = second; "
                           "let k = loop (i = usize(0)) { " + NEXT % "break a2;" + " }; "
                           "deallocate(k, r2); deallocate(m, r) } };"), "+1 +2 -2 -1 +3 +4 -4 -3 ")
GOOD["across a call"] = (work(OPEN, "loop () { break give(a, n); }", "deallocate(m, r);")
                         + "fn give(a: Allocation, n: usize) -> Allocation { loop (i = usize(0)) { "
                         + NEXT % "break a;" + " } }\n", ONCE)


def number(body, result):
    return (f"fn work(n: usize) -> usize {{ {body} }}\nfn main() -> unit {{ let a = work(usize(0)); let b = work(usize(5)); "
            f"assert(a == usize({result[0]})); assert(b == usize({result[1]})); }}\n", "")


# The nodes of each body are numbered from one, so these loops often have the same number in C.
GOOD["inner result"] = number("let m = loop (i = usize(1)) { let k = loop (j = usize(7)) { break j; }; break i; }; m", (1, 1))
GOOD["three loops"] = number(
    "loop (i = n) { let k = loop (j = usize(2)) { let l = loop (h = usize(3)) { break h; }; "
    "assert(l == usize(3)); break j; }; assert(k == usize(2)); break i; }", (0, 5))
GOOD["step from an inner loop"] = number(
    "loop (i = usize(0)) { if (i < n) { let k = loop (j = n) { if (j == usize(0)) { break usize(2); } else { "
    "break usize(1); } }; if (i < usize(9)) { continue(i + k); } else { break i; } } else { break i; } }", (0, 5))
GOOD["return from an inner loop"] = number(
    "loop (i = usize(0)) { let k = loop (j = usize(7)) { if (i == usize(2)) { return usize(50); } else { break j; } }; "
    + NEXT % "break i;" + " }", (0, 50))
GOOD["write in an inner loop"] = number(
    "let c = usize(3); let m = loop (i = usize(0)) { loop () { loan_write(c) { |s| store(s, i) }; break unit; }; "
    + NEXT % "break i;" + " }; let v = c; assert(v == m); v", (0, 5))
# The comparison holds in the inner loop as it does in a block.
GOOD["proof in an inner loop"] = number(
    "loop (i = usize(0)) { let k = loop (j = i) { if (j < usize(100)) { break j + usize(1); } else { break j; } }; "
    "if (i < n) { if (i < usize(9)) { continue(k); } else { break i; } } else { break i; } }", (0, 5))

# An owner that every Continue hands on is the same owner in every iteration (section 27.5).
CARRY = {
    "": "loop (i = usize(0), m = @) { if (i < n) { continue(i + usize(1), m); } else { break m; } }",
    ", in front": "loop (m = @, i = usize(0), k = u8(5)) { assert(k == u8(5)); "
                  "if (i < n) { continue(m, i + usize(1), k); } else { break m; } }",
    ", two Continues": "loop (i = usize(0), m = @) { if (i == usize(1)) { continue(i + usize(1), m); } else { unit }; "
                       "if (i < n) { continue(i + usize(1), m); } else { break m; } }",
    ", through names": "loop (i = usize(0), m = @) { let o = { m }; let p = loop () { break o; }; "
                       "if (i < n) { continue(i + usize(1), p); } else { break p; } }",
}
GOOD.update({f"carried {owner}{shape}": (work(before, text.replace("@", name), after), ONCE)
             for owner, (before, name, after) in OWNERS.items() for shape, text in CARRY.items()})
SAME = "loop (i = usize(0), m = @) { if (i < n) { # } else { break m; } }"


def carried(owner, again, last=None):
    before, name, after = OWNERS[owner]
    return work(before, SAME.replace("@", name).replace("#", again), after if last is None else last)


GOOD["carried, written through"] = (work(CELL, SAME.replace("@", "life").replace("#", "loan_read(m) { |s| "
                                    "let w = ref_from_ptr(write, cell, s); store(w, u8(7)) }; continue(i + usize(1), m);"),
                                    "let v = loan_read(m) { |s| let w = ref_from_ptr(read, cell, s); read(w) }; "
                                    "if (n == usize(0)) { assert(v == u8(2)); } else { assert(v == u8(7)); }; "
                                    + close("m", "a")), ONCE)
GOOD["carried, ended by a Return"] = (
    TYPES + "fn work(n: usize) -> unit { match try_allocate_one<u8>() { None => { unit }, Some(grant) => { " + OPEN
    + "loop (i = usize(0), m = a) { if (i < n) { continue(i + usize(1), m); } else { deallocate(m, r); return unit; } } } } }\n"
    + MAIN, ONCE)


def leave(result, value, body, begin="let d = lifetime_domain(); ", test=""):
    """No Break: every way out is a Return that has ended what is alive before the loop."""
    return ("struct Pair { x: u8, y: u32 }\nstruct Life { life: LifetimeDomain, n: u8 }\n"
            f"fn work(n: usize) -> {result} {{ {begin}{body.replace('@', f'return {value};')} }}\n"
            f"fn main() -> unit {{ let a = work(usize(0)); let b = work(usize(5)); {test} unit }}\n", "")


FINISH = "loop (i = usize(0)) { " + NEXT % "finalize_domain(d); @" + " }"
GOOD.update({f"no Break, {name}": leave(*rest) for name, rest in {
    "u8": ("u8", "u8(1)", FINISH, "let d = lifetime_domain(); ", "assert(a == b);"),
    "unit": ("unit", "unit", FINISH),
    "struct": ("Pair", "Pair { x: u8(1), y: u32(2) }", FINISH, "let d = lifetime_domain(); ",
               "let c = b@y; assert(c == u32(2));"),
    "Option": ("Option<u8>", "Option<u8>::Some(u8(1))", FINISH),
    "no parameter": ("u8", "u8(1)", "loop () { finalize_domain(d); @ }"),
    "two domains": ("u8", "u8(1)", FINISH.replace("finalize_domain(d)", "finalize_domain(e); finalize_domain(d)"),
                    "let d = lifetime_domain(); let e = lifetime_domain(); "),
    "a domain in a struct": ("u8", "k", FINISH.replace("finalize_domain(d)",
                             "let Life { life: d, n: k } = t; finalize_domain(d)"),
                             "let t = Life { life: lifetime_domain(), n: u8(7) }; ", "assert(a == u8(7)); assert(a == b);"),
    "two Returns": ("usize", "i", "loop (i = usize(0)) { if (i == usize(2)) { finalize_domain(d); return usize(50); } "
                    "else { unit }; " + NEXT % "finalize_domain(d); @" + " }", "let d = lifetime_domain(); ",
                    "assert(a == usize(0)); assert(b == usize(50));"),
    "a Return before the domain": ("u8", "u8(1)", FINISH,
                                   "if (n == usize(0)) { return u8(9); } else { unit }; let d = lifetime_domain(); ",
                                   "assert(a == u8(9)); assert(b == u8(1));"),
}.items()})
GOOD["no Break, an allocation"] = (
    "fn work(n: usize) -> u8 { let life = lifetime_domain(); match try_allocate_one<u8>() { "
    "None => { finalize_domain(life); return u8(2); }, Some(grant) => { " + OPEN
    + "let slot = into_slot<u8>(r); let cell = loan_read(life) { |s| initialize(slot, u8(2), s) }; "
    + "loop (i = usize(0)) { " + NEXT % ("let v = loan_read(life) { |s| let q = ref_from_ptr(read, cell, s); read(q) }; "
                                         + close("life", "a") + "return v;") + " } } } }\n"
    "fn main() -> unit { let a = work(usize(0)); let b = work(usize(3)); assert(a == u8(2)); assert(a == b); }\n", ONCE)
# The caller still has the domain that it lends, so only the one of the function has ended at each Return.
LENT = ("fn work(d: ref<read,LifetimeDomain>, p: ptr<u8>, n: usize) -> u8 { let own = lifetime_domain(); "
        "loop (i = usize(0)) { " + NEXT % "let q = ref_from_ptr(read, p, d); let v = read(q); finalize_domain(own); return v;"
        + " } }\nfn main() -> unit { match try_allocate_one<u8>() { None => { unit }, Some(grant) => { " + CELL
        + "let v = loan_read(life) { |s| work(s, cell, usize(3)) }; assert(v == u8(2)); " + close("life", "a") + " unit } } }\n")
GOOD["no Break, a domain that is lent"] = (LENT, "+1 -1 ")
TWO = (TYPES + "fn work(n: usize) -> unit { match try_allocate_one<u8>() { None => { unit }, Some(grant) => { " + OPEN
       + "match try_allocate_one<u8>() { None => { deallocate(a, r); unit }, Some(second) => { "
         "let OneBacking { allocation: b, raw: q } = second; loop (i = usize(0), x = a, y = b) { "
         "if (i < n) { continue(i + usize(1), @); } else { deallocate(y, q); deallocate(x, r); break unit; } } } } } } }\n" + MAIN)
GOOD["carried, two owners"] = (TWO.replace("@", "x, y"), "+1 +2 -2 -1 +3 +4 -4 -3 ")
BAD = {
    # The second iteration would release each allocation with the storage of the other.
    "carried, the two exchanged": (TWO.replace("@", "y, x"), "P14-LOOP-PRECISION"),
    "carried, one twice": (TWO.replace("@", "x, x"), "P3-USE-AFTER-CONSUME"),
    "carried, ended before": (carried("Allocation", "deallocate(m, r); continue(i + usize(1), m);"), "P3-USE-AFTER-CONSUME"),
    "carried, forgotten at the end": (carried("Allocation", "continue(i + usize(1), m);", "").replace("break m;", "break unit;"),
                                      "P5-SCOPE-OBLIGATION"),
    # The pointer names the first object in every iteration.
    "carried, another object": (carried("LifetimeDomain", "let t = loan_exclusive_read(m) { |z| destroy(cell, z) }; "
                                        "let o = loan_read(m) { |s| initialize(t, u8(3), s) }; continue(i + usize(1), m);"),
                                "P14-LOOP-PRECISION"),
    "carried, a fact of the first": (carried("LifetimeDomain", "let v = loan_read(m) { |s| let q = ref_from_ptr(read, cell, s); "
                                             "read(q) }; let d = v - u8(2); loan_read(m) { |s| let w = ref_from_ptr(write, cell, s); "
                                             "store(w, u8(0)) }; continue(i + usize(1), m);"), "INTEGER-ARITHMETIC-PRECISION"),
    "one Return of two forgets": (LENT.replace("if (i < n)", "if (i == usize(1)) { return u8(2); } else { unit }; if (i < n)"),
                                  "P5-SCOPE-OBLIGATION"),
    "a Return that forgets": (leave("u8", "u8(1)", "loop (i = usize(0)) { if (i == usize(2)) { return u8(2); } else { unit }; "
                                    + NEXT % "finalize_domain(d); @" + " }")[0], "P5-SCOPE-OBLIGATION"),
    "a Return that ends twice": (leave("u8", "u8(1)", FINISH.replace("finalize_domain(d)", "finalize_domain(d); finalize_domain(d)"))[0],
                                 "P3-USE-AFTER-CONSUME"),
    "ended before the next iteration": (leave("u8", "u8(1)", "loop (i = usize(0)) { finalize_domain(d); " + NEXT % "@" + " }")[0],
                                        "P14-CONTINUE-AVAILABILITY"),
    "forgotten": (work(OPEN, SHAPES["one break"].replace("@", "a"), ""), "P5-SCOPE-OBLIGATION"),
    "ended twice": (work(OPEN, SHAPES["one break"].replace("@", "a"), "deallocate(m, r); deallocate(a, r);"),
                    "P3-USE-AFTER-CONSUME"),
    "ended in the loop": (work(OPEN, "loop () { deallocate(a, r); break a; }", "deallocate(m, r);"),
                          "P3-USE-AFTER-CONSUME"),
    "ended by the inner loop": (work(OPEN, "loop () { let k = loop () { break a; }; break a; }", "deallocate(m, r);"),
                                "P3-USE-AFTER-CONSUME"),
    "no proof in an inner loop": (number("loop (i = n) { let k = loop (j = i) { break j + usize(1); }; break k; }",
                                         (1, 6))[0], "USIZE-ADDITION-PRECISION"),
}
TRACE = """#include <stdio.h>
#include <stdlib.h>
void *__real_malloc(size_t);
void __real_free(void *);
static void *seen[8];
static int count;
void *__wrap_malloc(size_t size) {
    void *const p = __real_malloc(size);
    seen[count++] = p;
    printf("+%d ", count);
    return p;
}
void __wrap_free(void *p) {
    int i = count;
    while (i && seen[i - 1] != p) --i;
    printf("-%d ", i);
    if (i) seen[i - 1] = NULL;
    __real_free(p);
}
"""


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, timeout=120)


def good(name):
    text, trace = GOOD[name]
    with tempfile.TemporaryDirectory() as directory:
        nl, c, exe = (Path(directory) / f"a{end}" for end in (".nl", ".c", ""))
        nl.write_text(text)
        done = run(newlangc, str(nl))
        if done.returncode:
            return f"{name}: {done.returncode}: {done.stderr[:300]}"
        c.write_text(done.stdout)
        done = run(cc, *FLAGS, str(c), str(support), "-o", str(exe))
        if done.returncode:
            return f"{name}: the C does not compile: {done.stderr[:600]}"
        done = run(str(exe))
        if done.returncode or done.stdout != trace:
            return f"{name}: {done.returncode}: {done.stdout!r}, not {trace!r}: {done.stderr[:600]}"
    return None


def bad(name):
    text, code = BAD[name]
    with tempfile.TemporaryDirectory() as directory:
        nl = Path(directory) / "a.nl"
        nl.write_text(text)
        done = run(newlangc, "--check", str(nl))
    return None if done.returncode == 3 and f"[{code}]" in done.stderr else f"{name}: {done.returncode}: {done.stderr[:300]}"


with tempfile.TemporaryDirectory() as shared, ThreadPoolExecutor() as pool:
    support = Path(shared) / "trace.c"
    support.write_text(TRACE)
    failures = [*filter(None, pool.map(good, GOOD)), *filter(None, pool.map(bad, BAD))]
print(*failures, sep="\n")
print(f"{len(GOOD)} programs run, {len(BAD)} refused, {len(failures)} failures")
sys.exit(bool(failures))
