#!/usr/bin/env python3
"""Owners of a ptr that a function receives, and arms not entered (#2676).

    python3 owners.py NEWLANGC CC received|unentered

Each body runs in the function that allocates and in functions that take its
owners whole, in parts, or in a sum beside a ref and a span. The place changes
neither the answer nor the result. What is right runs under the sanitizers,
with every allocation failing once, and nothing is left. --check and the C
give one answer."""

import concurrent.futures
import pathlib
import subprocess
import sys
import tempfile

HEAD = """struct Letter { seal: u8 }
struct Claim { root: ptr<Letter>, room: Allocation, rule: LifetimeDomain }
sum Cabinet { Vacant, Sealed(Claim), }
struct Cell { x: u8 }
fn shut(c: Claim) -> u8 {
  let Claim { root, room, rule } = c;
  let old = loan_read(rule) { |s|
    let w = ref_from_ptr(read, root, s); read(w@seal) };
  let empty = loan_exclusive_read(rule) { |e| destroy(root, e) };
  let raw = erase_slot<Letter>(empty);
  finalize_domain(rule); deallocate(room, raw); old
}
fn open(v: u8) -> Cabinet { match try_allocate_one<Letter>() {
  None => { Cabinet::Vacant }, Some(grant) => {
    let OneBacking { allocation: room, raw } = grant;
    let place = into_slot<Letter>(raw); let rule = lifetime_domain();
    let root = loan_read(rule) { |s|
      initialize(place, Letter { seal: v }, s) };
    Cabinet::Sealed(Claim { root: root, room: room, rule: rule }) }, } }
fn close(c: Cabinet) -> u8 {
  match c { Vacant => { u8(0) }, Sealed(k) => { shut(k) }, } }
fn put(p: ptr<Letter>, l: ref<read,LifetimeDomain>, v: u8) -> unit {
  let w = ref_from_ptr(write, p, l); store(w@seal, v) }
"""
TAIL = "\nfn main() -> unit { unit }\n"


def write(p, u, v):
    return (f"loan_read({u}) {{ |s| let w = ref_from_ptr(write, {p}, s); "
            f"store(w@seal, {v}) }};")


def turns(body, end="d"):
    return (f"let n = loop (i = u8(0)) {{ if (i >= {end}) {{ break i; }} "
            f"else {{ unit }}; {body} continue(i + u8(1)); }};")


def end(one="r1", two="r2"):
    return (f"let y1 = shut(Claim {{ root: {one}, room: m1, rule: u1 }}); "
            f"let y2 = shut(Claim {{ root: {two}, room: m2, rule: u2 }}); "
            "if (y1 < u8(10) && y2 < u8(10)) { y1 * u8(10) + y2 } "
            "else { u8(255) }")


REMADE = ("let e = loan_exclusive_read(u1) { |w| destroy(r1, w) }; "
          "let q = loan_read(u1) { |s| "
          "initialize(e, Letter { seal: u8(6) }, s) }; ")
LOANED = ("loan_read(u1) { |s| " + turns(
    "let w = ref_from_ptr(write, r1, s); store(w@seal, i);") + " unit };")
# The owners are r1, m1, u1 with 2 in the letter, and r2, m2, u2 with 3.
RIGHT = {
    "loop": (turns(write("r1", "u1", "i")) + end(),
             lambda d: (d - 1 if d else 2, 3)),
    "loop-in-loan": (LOANED + end(), lambda d: (d - 1 if d else 2, 3)),
    "loop-call": (turns("loan_read(u1) { |s| put(r1, s, i) };") + end(),
                  lambda d: (d - 1 if d else 2, 3)),
    "loop-both": (turns(write("r1", "u1", "i") + write("r2", "u2", "u8(7)"))
                  + end(), lambda d: (d - 1, 7) if d else (2, 3)),
    "loop-second": (write("r1", "u1", "u8(5)")
                    + turns(write("r2", "u2", "i")) + end(),
                    lambda d: (5, d - 1 if d else 3)),
    "loop-nested": (turns(
        "let o = loop (j = u8(0)) { if (j >= u8(2)) { break j; } else { unit }"
        "; " + write("r1", "u1", "j") + " continue(j + u8(1)); };") + end(),
                    lambda d: (1 if d else 2, 3)),
    "loop-if": (turns("if (i < u8(2)) { " + write("r1", "u1", "i")
                      + " } else { " + write("r2", "u2", "i") + " };")
                + end(), lambda d: (min(d, 2) - 1 if d else 2,
                                    d - 1 if d > 2 else 3)),
    "if": ("if (d < u8(3)) { " + write("r1", "u1", "d")
           + " } else { unit }; " + end(),
           lambda d: (d if d < 3 else 2, 3)),
    "if-each": ("if (d < u8(3)) { " + write("r1", "u1", "d")
                + " } else { " + write("r2", "u2", "u8(8)") + " }; " + end(),
                lambda d: (d, 3) if d < 3 else (2, 8)),
    "remade": (REMADE + turns(write("q", "u1", "i")) + end("q"),
               lambda d: (d - 1 if d else 6, 3)),
    "remade-if": (REMADE + "let z = Claim { root: q, room: m1, rule: u1 }; "
                  "let k = if (d < u8(3)) { z } else { z }; "
                  "let Claim { root: h, room: m, rule: u } = k; "
                  + end("h").replace("m1", "m").replace("u1", "u"),
                  lambda d: (6, 3)),
    "remade-ends": (REMADE + "let k = Cabinet::Sealed(Claim { root: q, "
                    "room: m1, rule: u1 }); if (d < u8(3)) { let a = close(k);"
                    " let b = shut(Claim { root: r2, room: m2, rule: u2 }); "
                    "u8(63) } else { let b = shut(Claim { root: r2, room: m2, "
                    "rule: u2 }); let a = close(k); u8(63) }",
                    lambda d: (6, 3)),
}
DOMAIN = ("ALLOCATED-DOMAIN-MISMATCH", "P8-RELATIVE-DOMAIN")
LEAK = "P5-SCOPE-OBLIGATION"
WRONG = {
    "other-domain": (turns(write("r1", "u2", "i")) + end(),
                     DOMAIN),
    "other-domain-later": (write("r1", "u1", "d")
                           + turns(write("r1", "u2", "i")) + end(),
                           DOMAIN),
    "two-domains": ("if (d < u8(3)) { " + write("r1", "u1", "d")
                    + " } else { " + write("r1", "u2", "d") + " }; " + end(),
                    DOMAIN),
    "left": (turns(write("r1", "u1", "i"))
             + "shut(Claim { root: r1, room: m1, rule: u1 })", (LEAK,)),
    "crossed": (turns(write("r1", "u1", "i"))
                + end().replace("rule: u1", "rule: u3")
                .replace("rule: u2", "rule: u1").replace("u3", "u2"),
                DOMAIN),
    "ended-in-loop": (turns("let e = loan_exclusive_read(u1) { |w| "
                            "destroy(r1, w) }; let b = erase_slot<Letter>(e);")
                      + end(), ("P14-ITERATION-ESCAPE", "P14-LOOP-PRECISION",
                                LEAK, "P3-STALE-POINTER")),
    "stale": (REMADE + turns(write("r1", "u1", "i")) + end("q"),
              ("P3-STALE-POINTER",)),
    "remade-left": (REMADE + "let k = Cabinet::Sealed(Claim { root: q, room: "
                    "m1, rule: u1 }); let b = shut(Claim { root: r2, room: "
                    "m2, rule: u2 }); if (d < u8(3)) { close(k) } else { "
                    "u8(63) }",
                    (LEAK, "P6-AVAILABILITY-JOIN")),
    "number": (turns(write("r1", "u1", "u8(9)"))
               + "let v = loan_read(u1) { |s| let w = ref_from_ptr(read, r1, "
               "s); read(w@seal) }; let t = Array<u8,4> { u8(1), u8(2), u8(3),"
               " u8(4) }; let g = loan_read(t) { |q| read(element(array_span("
               "q), usize(v))) }; " + end(), ("SPAN-ELEMENT-BOUNDS",)),
}
PARTS = "r{0}: ptr<Letter>, m{0}: Allocation, u{0}: LifetimeDomain"
APART = "let Claim {{ root: r{0}, room: m{0}, rule: u{0} }} = a{0}; "


def places(body):
    """The same body where the owners are made, and behind three calls."""
    both = APART.format(1) + APART.format(2)

    def go(inner, functions=""):
        return (HEAD + functions + "export(c) fn go(d: u8) -> u8 { match "
                "open(u8(2)) { Vacant => { u8(0) }, Sealed(a1) => { match "
                "open(u8(3)) { Vacant => { let o = shut(a1); u8(0) }, "
                f"Sealed(a2) => {{ {inner} }}, }} }}, }} }}" + TAIL)

    yield "here", go(both + body)
    yield "whole", go("cut(a1, a2, d)", "fn cut(a1: Claim, a2: Claim, d: u8) "
                      f"-> u8 {{ {both}{body} }}\n")
    yield "parts", go(both + "cut(r1, m1, u1, r2, m2, u2, d)",
                      f"fn cut({PARTS.format(1)}, {PARTS.format(2)}, d: u8) "
                      f"-> u8 {{ {body} }}\n")
    # The ref and the span are written beside the owners.
    yield "sum", go(
        "let c = Cell { x: u8(1) }; let t = Array<u8,2> { u8(1), u8(2) }; "
        "let o = loan_write(c) { |x| loan_write(t) { |y| "
        "cut(Cabinet::Sealed(a1), x, array_span(y), a2, d) } }; "
        "let g = loan_read(t) { |q| read(element(array_span(q), usize(1))) }; "
        "if (c@x == u8(4) && g == u8(5)) { o } else { u8(254) }",
        "fn cut(h: Cabinet, x: ref<write,Cell>, y: span<write,u8>, a2: Claim, "
        "d: u8) -> u8 { store(x@x, u8(4)); if (len(y) > usize(1)) { "
        "store(element(y, usize(1)), u8(5)) } else { unit }; match h { "
        f"Vacant => {{ shut(a2) }}, Sealed(a1) => {{ {both}{body} }}, }} }}\n")


LOOKUP = ("let t = Array<u8,4> { u8(1), u8(2), u8(3), u8(4) }; loan_read(t) "
          "{ |q| read(element(array_span(q), usize(d))) }")
KNOWN = "let k = Cabinet::Sealed(a); "
# In a place that nothing enters: with a an owner that has 2 in its letter.
ARMS = {
    "vacant-opens": (KNOWN + "match k { Vacant => { close(open(u8(7))) }, "
                     "Sealed(y) => { shut(y) }, }", lambda d: 2),
    "vacant-returns": (KNOWN + "match k { Vacant => { let z = close(open("
                       "u8(7))); return z; }, Sealed(y) => { shut(y) }, }",
                       lambda d: 2),
    "vacant-keeps": (KNOWN + "match k { Vacant => { match open(u8(7)) { Vacant"
                     " => { u8(1) }, Sealed(b) => { let j = Cabinet::Sealed(b)"
                     "; match j { Vacant => { close(open(u8(1))) }, Sealed(c) "
                     "=> { shut(c) }, } }, } }, Sealed(y) => { shut(y) }, }",
                     lambda d: 2),
    "vacant-loops": (KNOWN + "match k { Vacant => { let n = loop (i = u8(0)) {"
                     " if (i >= d) { break i; } else { unit }; let z = close("
                     "open(i)); continue(i + u8(1)); }; n }, Sealed(y) => { "
                     "shut(y) }, }", lambda d: 2),
    "facts-vacant": ("let o = shut(a); look(d < u8(4), d)",
                     lambda d: 1 if d < 4 else 3),
    "facts-freed": ("look_freed(a, d < u8(4), d)", lambda d: 2),
    "facts-sealed": ("let o = shut(a); if (d < u8(4)) { match open(u8(1)) { "
                     "Vacant => { u8(1) }, Sealed(z) => { let p = shut(z); "
                     + LOOKUP + " }, } } else { u8(9) }",
                     lambda d: d + 1 if d < 4 else 9),
    "facts-returned": ("let o = shut(a); if (d >= u8(4)) { return u8(9); } "
                       "else { unit }; match open(u8(1)) { Vacant => { u8(1) }"
                       ", Sealed(z) => { let p = shut(z); " + LOOKUP + " }, }",
                       lambda d: d + 1 if d < 4 else 9),
}
# The index is a number that the conditions say nothing of.
LOOKS = ("fn look(b: bool, d: u8) -> u8 { if (b) { u8(1) } else { if (b) { "
         "match open(u8(1)) { Vacant => { " + LOOKUP + " }, Sealed(z) => { "
         "shut(z) }, } } else { u8(3) } } }\n"
         "fn look_freed(a: Claim, b: bool, d: u8) -> u8 { if (b) { shut(a) } "
         "else { if (b) { match open(u8(1)) { Vacant => { shut(a) }, "
         "Sealed(z) => { let o = shut(a); let p = shut(z); " + LOOKUP
         + " }, } } else { shut(a) } } }\n")
ARMS_WRONG = {
    "left": (KNOWN + "match k { Vacant => { close(open(u8(7))) }, Sealed(y) "
             "=> { u8(1) }, }", (LEAK,)),
    "vacant-left": (KNOWN + "match k { Vacant => { match open(u8(7)) { Vacant "
                    "=> { u8(1) }, Sealed(b) => { u8(1) }, } }, Sealed(y) => "
                    "{ shut(y) }, }", (LEAK,)),
    "twice": (KNOWN + "let z = match k { Vacant => { close(open(u8(7))) }, "
              "Sealed(y) => { shut(y) }, }; close(k)",
              ("P3-USE-AFTER-CONSUME",)),
    "facts-past": ("let o = shut(a); if (d <= u8(4)) { match open(u8(1)) { "
                   "Vacant => { u8(1) }, Sealed(z) => { let p = shut(z); "
                   + LOOKUP + " }, } } else { u8(9) }",
                   ("SPAN-ELEMENT-BOUNDS",)),
    "facts-other": ("let o = shut(a); let n = if (d < u8(4)) { u8(1) } else { "
                    "u8(2) }; match open(u8(1)) { Vacant => { u8(1) }, "
                    "Sealed(z) => { let p = shut(z); " + LOOKUP + " }, }",
                    ("SPAN-ELEMENT-BOUNDS",)),
}
DRIVER = """#include "LABEL.h"
#include <stdio.h>
#include <stdlib.h>
static int left = -1;
static long live;
void *__real_malloc(size_t);
void __real_free(void *);
void *__wrap_malloc(size_t n) {
    if (left == 0) { left = -1; return NULL; }
    if (left > 0) left--;
    void *p = __real_malloc(n);
    if (p) live++;
    return p;
}
void __wrap_free(void *p) { if (p) live--; __real_free(p); }
int main(void) {
    static const unsigned wanted[] = {WANTED};
    for (int fail = -1; fail < 4; ++fail)
        for (unsigned d = 0; d < 6; ++d) {
            left = fail;
            const unsigned got = go((unsigned char)d);
            left = -1;
            if (live) return 2;
            if (fail == -1 && got != wanted[d]) return 3;
        }
    return 0;
}
"""


def programs(part):
    if part == "received":
        for name, (body, value) in RIGHT.items():
            wanted = [value(d)[0] * 10 + value(d)[1] for d in range(6)]
            for place, text in places(body):
                yield f"{name}-{place}", text, None, wanted
        for name, (body, codes) in WRONG.items():
            for place, text in places(body):
                yield f"{name}-{place}", text, codes, None
        return
    go = (LOOKS + "export(c) fn go(d: u8) -> u8 { match open(u8(2)) { "
          "Vacant => { u8(0) }, Sealed(a) => { BODY }, } }" + TAIL)
    for name, (body, value) in ARMS.items():
        yield (name, HEAD + go.replace("BODY", body), None,
               [value(d) for d in range(6)])
    for name, (body, codes) in ARMS_WRONG.items():
        yield name, HEAD + go.replace("BODY", body), codes, None


def run(job):
    compiler, cc, folder, (label, text, codes, wanted) = job
    label = label.replace("-", "_")
    source = folder / f"{label}.nl"
    source.write_text(text)
    for entry in (["--check"], ["--emit-c-library", str(folder / label)]):
        done = subprocess.run([compiler, *entry, str(source)],
                              capture_output=True, text=True)
        if codes is None and done.returncode:
            return f"{label}: {entry[0]} refuses: {done.stderr}"
        if codes and (done.returncode != 3 or
                      not any(f"[{code}]" in done.stderr for code in codes)):
            return f"{label}: {entry[0]}, wanted {codes}: {done.stderr}"
    if codes:
        return None
    driver, out = folder / f"{label}_use.c", folder / f"{label}.out"
    driver.write_text(DRIVER.replace("LABEL", label).replace(
        "WANTED", ", ".join(map(str, wanted))))
    for command in ([cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror",
                     "-fsanitize=address,undefined",
                     "-fno-sanitize-recover=all",
                     "-Wl,--wrap=malloc,--wrap=free",
                     str(folder / f"{label}.c"), str(driver), "-o", str(out)],
                    [str(out)]):
        ran = subprocess.run(command, capture_output=True, text=True)
        if ran.returncode:
            return f"{label}: {command[0]}: {ran.returncode} {ran.stderr}"
    return None


def main():
    compiler, cc, part = sys.argv[1:4]
    with tempfile.TemporaryDirectory() as folder:
        jobs = [(compiler, cc, pathlib.Path(folder), program)
                for program in programs(part)]
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            faults = [fault for fault in pool.map(run, jobs) if fault]
    for fault in faults:
        print(fault)
    print(f"{part}: {len(jobs) - len(faults)} of {len(jobs)} as expected")
    sys.exit(bool(faults))


if __name__ == "__main__":
    main()
