"""What a result is a Copy of, and what a caller proves from that without the body (#2596).

usage: origins.py NEWLANGC CC SANITIZER
"""
import json
import random
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:]
PROGRAMS = 40
NONE = 987654
PARTS = {("a", "."): "x[0]", ("b", "."): "x[1]", ("p", "i"): "x[2]", ("p", "j"): "x[3]",
         ("s", "?L.i"): "x[4]", ("s", "?L.j"): "x[5]", ("s", "?R"): "x[4]"}

CHOOSE = """struct Claim { data: HeapArray<u8>, tag: u8 }
fn close(k: Claim) -> u8 { let Claim { data, tag } = k; release_heap(data); tag }
fn choose(a: Claim, b: Claim, p: bool) -> Claim { @choose@ }
export(c) fn go(p: bool) -> u8 {
    match try_heap_array<u8>(usize(8)) { None => { u8(0) }, Some(x) => {
        match try_heap_array<u8>(usize(4)) { None => { release_heap(x); u8(0) }, Some(y) => {
            let k = choose(Claim { data: x, tag: u8(5) }, Claim { data: y, tag: u8(6) }, p);
            let Claim { data: kept, tag } = k;
            let seen = loan_read(kept) { |h| let s = array_span(h); @use@ };
            release_heap(kept);
            seen
        }, }
    }, }
}
fn main() -> unit { unit }
"""
PLAIN = "if (p) { let o = close(b); a } else { let o = close(a); b }"
THIRD = "read(element(s, usize(3)))"
TAG = "tag + u8(249)"
OPENED = "let Claim { data, tag } = a; "
OTHER = """match try_heap_array<u8>(usize(1)) { None => { let o = close(b); a }, Some(n) => {
    let o = close(a); let q = close(b); Claim { data: n, tag: u8(9) } }, }"""
CASES = [  # the body of `choose`, what the caller needs, and what decides the caller, or NULL if that is not true
    (PLAIN, THIRD, "summaries"),
    (PLAIN, TAG, "summaries"),
    # The condition is no part of a summary. The body still proves it.
    (PLAIN, "if (p) { read(element(s, usize(7))) } else { u8(0) }", "bodies"),
    (PLAIN, "read(element(s, usize(4)))", None),
    (PLAIN, "if (p) { u8(0) } else { read(element(s, usize(7))) }", None),
    (PLAIN, "tag + u8(250)", None),
    (OPENED + "let o = close(b); Claim { data: data, tag: u8(200) }", TAG, None),
    # One way out gives `a`, and the other one does not.
    ("if (p) { let o = close(b); return a; } else { unit }; " + OPENED + "let o = close(b); Claim { data: data, tag: u8(200) }",
     TAG, None),
    (OPENED + "let o = close(b); Claim { data: data, tag: u8(200) }", THIRD, "summaries"),
    (OPENED + "let o = close(b); Claim { data: data, tag: tag / u8(2) }", TAG, "bodies"),
    (OTHER, THIRD, None),
    (OTHER, TAG, None),
]

# The same with a sum. What is in each variant has its own origins.
CABINET = """struct Claim { data: HeapArray<u8>, tag: u8 }
sum Cabinet { Vacant, Sealed(Claim), Spare(Claim), }
fn drop(k: Claim) -> u8 { let Claim { data, tag } = k; release_heap(data); tag }
fn close(c: Cabinet) -> u8 { match c { Vacant => { u8(0) }, Sealed(k) => { drop(k) }, Spare(k) => { drop(k) }, } }
fn choose(a: Cabinet, b: Cabinet, p: bool) -> Cabinet { @choose@ }
export(c) fn go(p: bool) -> u8 {
    match try_heap_array<u8>(usize(8)) { None => { u8(0) }, Some(x) => {
        match try_heap_array<u8>(usize(4)) { None => { release_heap(x); u8(0) }, Some(y) => {
            match choose(@first@, Cabinet::Sealed(Claim { data: y, tag: u8(6) }), p) { Vacant => { u8(0) },
                Sealed(k) => { let Claim { data: kept, tag } = k;
                    let seen = loan_read(kept) { |h| let s = array_span(h); @use@ }; release_heap(kept); seen },
                Spare(k) => { let o = drop(k); u8(0) }, }
        }, }
    }, }
}
fn main() -> unit { unit }
"""
SEALED = "Cabinet::Sealed(Claim { data: x, tag: u8(5) })"
SPARE = "Cabinet::Spare(Claim { data: x, tag: u8(5) })"
VACANT = "{ release_heap(x); Cabinet::Vacant }"
NEW = "let Claim { data, tag } = k; Cabinet::Sealed(Claim { data: data, tag: u8(200) })"


def opened(name, body):
    return f"match {name} {{ Vacant => {{ Cabinet::Vacant }}, Sealed(k) => {{ {body} }}, Spare(k) => {{ Cabinet::Spare(k) }}, }}"


SUMS = [  # the first argument, and then as above
    (SEALED, PLAIN, THIRD, "summaries"),
    (SEALED, PLAIN, TAG, "summaries"),
    (SEALED, PLAIN, "read(element(s, usize(4)))", None),
    (SEALED, PLAIN, "tag + u8(250)", None),
    (SEALED, "let o = close(b); " + opened("a", "Cabinet::Sealed(k)"), TAG, "summaries"),
    # Only one arm has the variant.
    (SEALED, "if (p) { let o = close(b); a } else { let o = close(a); let q = close(b); Cabinet::Vacant }", TAG, "summaries"),
    (SEALED, f"if (p) {{ let o = close(b); a }} else {{ let o = close(a); {opened('b', NEW)} }}", TAG, None),
    # Another variant.
    (SEALED, "let o = close(b); " + opened("a", "Cabinet::Spare(k)"), TAG, None),
    # Other contents.
    (SEALED, "let o = close(b); " + opened("a", NEW), TAG, None),
    (SEALED, "let o = close(b); " + opened("a", NEW), THIRD, "summaries"),
    (SEALED, "let o = close(b); " + opened("a", """match try_heap_array<u8>(usize(1)) { None => { Cabinet::Sealed(k) },
        Some(n) => { let q = drop(k); Cabinet::Sealed(Claim { data: n, tag: u8(1) }) }, }"""), THIRD, None),
    # The arguments have different variants.
    (VACANT, PLAIN, TAG, "bodies"),
    (SPARE, PLAIN, TAG, "bodies"),
    (SPARE, PLAIN, "read(element(s, usize(7)))", None),
]

# An iteration moves each content by one place. The one that is not long enough, or too large, arrives after two.
SHIFT = """fn nop(n: u8) -> u8 { n }
fn f(a: u8, b: u8, p: bool) -> u8 { let n = nop(a); loop (x = a, y = a, z = b, i = usize(0)) {
    if (i < usize(5)) { continue(y, z, b, i + usize(1)); } else { break x; } } }
export(c) fn go(p: bool) -> u8 { f(u8(1), u8(@last@), p) + u8(200) }
fn main() -> unit { unit }
"""
RING = """struct Claim { data: HeapArray<u8> }
fn f(a: Claim, b: Claim, c: Claim, d: Claim) -> Claim { loop (i = usize(0)) { if (i < usize(3)) {
    match try_heap_array<u8>(usize(1)) { None => { unit }, Some(n) => {
        let t = loan_write(a) { |x| replace(x@data, n) }; let u = loan_write(b) { |x| replace(x@data, t) };
        let v = loan_write(c) { |x| replace(x@data, u) }; let w = loan_write(d) { |x| replace(x@data, v) };
        release_heap(loan_write(a) { |x| replace(x@data, w) }) }, };
    continue(i + usize(1)); } else { break unit; } };
    let Claim { data: l } = b; release_heap(l); let Claim { data: m } = c; release_heap(m);
    let Claim { data: n } = d; release_heap(n); a }
export(c) fn go() -> u8 { match try_heap_array<u8>(usize(8)) { None => { u8(0) }, Some(h) => {
    match try_heap_array<u8>(usize(@last@)) { None => { release_heap(h); u8(0) }, Some(i) => {
    match try_heap_array<u8>(usize(8)) { None => { release_heap(h); release_heap(i); u8(0) }, Some(j) => {
    match try_heap_array<u8>(usize(8)) { None => { release_heap(h); release_heap(i); release_heap(j); u8(0) }, Some(k) => {
        let r = f(Claim { data: h }, Claim { data: i }, Claim { data: j }, Claim { data: k });
        let seen = loan_read(r@data) { |x| let s = array_span(x); read(element(s, usize(3))) };
        let Claim { data } = r; release_heap(data); seen }, } }, } }, } }, } }
fn main() -> unit { unit }
"""
LOOPS = [(SHIFT, 200, 3), (SHIFT, 2, 0), (RING, 1, 3), (RING, 4, 0)]


def run(*command):
    return subprocess.run(list(map(str, command)), capture_output=True, text=True)


def lines(source):
    result = run(newlangc, "--audit-summaries", source)
    return result.returncode, [json.loads(line) for line in result.stdout.splitlines()], result.stderr


def choose(source):
    for text, first, body, use, decided in [(CHOOSE, "", *case) for case in CASES] + [(CABINET, *case) for case in SUMS]:
        source.write_text(text.replace("@choose@", body).replace("@use@", use).replace("@first@", first))
        code = run(newlangc, "--check", source).returncode
        assert code == (0 if decided else 3), (first, body, use, code)
        made = {line["definition"]: line for line in lines(source)[1] if "definition" in line}
        assert not decided or made["go"]["decided"] == decided, (first, body, use, made)


def loops(source):
    for text, last, expected in LOOPS:
        source.write_text(text.replace("@last@", str(last)))
        result = run(newlangc, "--check", source)
        assert result.returncode == expected, (last, result.returncode, result.stderr, text)


class Writer:
    """One random program. Its functions get the same parameters and give a pair or a sum."""

    def __init__(self, seed):
        self.random, self.names, self.functions = random.Random(seed), 0, []
        self.text = ("struct P { i: usize, j: usize }\nsum S { E, L(P), R(usize), }\nfn quarter(n: usize) -> usize { n / usize(4) }\n"
                     "fn main() -> unit { unit }\n")
        for k in range(self.random.randrange(1, 4)):
            self.text += f"fn f{k}(a: usize, b: usize, p: P, s: S, c: bool, d: bool) -> P {{ {self.body(self.pair)} }}\n"
            self.text += f"fn g{k}(a: usize, b: usize, p: P, s: S, c: bool, d: bool) -> S {{ {self.body(self.sum)} }}\n"
            self.functions.append(f"f{k}")
            arms = {"i": "L(r) => { r@i }, E => { none }, R(r) => { none },", "j": "L(r) => { r@j }, E => { none }, R(r) => { none },",
                    "r": "R(r) => { r }, E => { none }, L(r) => { none },"}
            for part, arm in arms.items():
                given = (f"(a: usize, b: usize, i: usize, j: usize, k: usize, l: usize, v: u8, c: bool, d: bool) -> usize "
                         "{ let s = if (v == u8(0)) { S::E } else { if (v == u8(1)) { S::L(P { i: k, j: l }) } else { S::R(k) } }; ")
                called = "(a, b, P { i: i, j: j }, s, c, d)"
                if part != "r":
                    self.text += f"export(c) fn wf{k}{part}{given}let r = f{k}{called}; r@{part} }}\n"
                self.text += f"export(c) fn wg{k}{part}{given}match g{k}{called} {{ {arm.replace('none', f'usize({NONE})')} }} }}\n"

    def name(self):
        self.names += 1
        return f"v{self.names}"

    def pick(self, known):
        return self.random.choice(known)

    def pair(self, known):
        return f"P {{ i: {self.pick(known)}, j: {self.pick(known)} }}"

    def sum(self, known):
        way = self.random.random()
        if way < 0.3:
            return "s"
        if way < 0.4:
            return f"match s {{ L(z) => {{ S::L(z) }}, E => {{ S::R({self.pick(known)}) }}, R(z) => {{ S::R(z) }}, }}"
        if way < 0.6:
            return f"if ({self.truth(known)}) {{ {self.sum(known)} }} else {{ {self.sum(known)} }}"
        return self.pick([f"S::L({self.pair(known)})", f"S::R({self.pick(known)})", "S::E"])

    def truth(self, known):
        return self.pick([f"{self.pick(known)} < {self.pick(known)}", "c", "d", f"{self.pick(known)} == {self.pick(known)}"])

    def value(self, known, depth=0):
        way = self.random.random()
        if way < 0.55 or depth > 2:
            return self.pick(known)
        if way < 0.62:
            return f"usize({self.random.randrange(200)})"
        if way < 0.72:
            return f"{{ {self.value(known, depth + 1)} / usize({self.random.randrange(1, 4)}) }}"
        if way < 0.77:
            return (f"match s {{ L(z) => {{ z@{self.pick('ij')} }}, E => {{ {self.pick(known)} }}, "
                    f"R(z) => {{ {self.pick(['z', *known])} }}, }}")
        if way < 0.9:
            return f"if ({self.truth(known)}) {{ {self.value(known, depth + 1)} }} else {{ {self.value(known, depth + 1)} }}"
        return (f"match if ({self.truth(known)}) {{ Option<usize>::Some({self.pick(known)}) }} else {{ Option<usize>::None }} "
                f"{{ Some(z) => {{ z }}, None => {{ {self.pick(known)} }}, }}")

    def body(self, end):
        known = ["a", "b", "p@i", "p@j"]
        # The summary of `quarter` does not prove this. So the body of every callee is opened.
        out = "let more = { quarter(usize(31)) - usize(2) }; " if self.random.random() < 0.4 else ""
        for _ in range(self.random.randrange(4)):
            new, way = self.name(), self.random.random()
            if way < 0.3:
                out += f"let {new} = {self.value(known)}; "
                known.append(new)
            elif way < 0.45:
                out += (f"let {new} = {self.pair(known)}; let {new}w = loan_write({new}@{self.pick('ij')}) "
                        f"{{ |w| replace(w, {self.pick(known)}) }}; ")
                known += [f"{new}@i", f"{new}@j", f"{new}w"]
            elif way < 0.6:
                if self.random.random() < 0.5:
                    out += f"if (usize(150) < a || usize(150) < b) {{ return {end(known)}; }} else {{ unit }}; "
                step = self.value([f"{new}x", self.pick(known), *known[:2]])
                out += (f"let {new} = loop ({new}x = {self.pick(known)}, n = usize(0)) {{ if (n < usize(2)) "
                        f"{{ continue({step}, n + usize(1)); }} else {{ break {new}x; }} }}; ")
                known.append(new)
            elif way < 0.7:
                out += f"if ({self.truth(known)}) {{ return {end(known)}; }} else {{ unit }}; "
            elif way < 0.95 and self.functions:
                called, got = self.pick(self.functions), []
                for call in range(self.random.choice((1, 2, 2))):
                    out += (f"let {new}{call} = {called}({self.pick(known)}, {self.pick(known)}, {self.pair(known)}, "
                            f"{self.sum(known)}, {self.pick('cd')}, {self.pick('cd')}); ")
                    got += [f"{new}{call}@i", f"{new}{call}@j"]
                known += got * 3
            else:
                out += (f"let {new}s = Array<usize,3> {{ {self.pick(known)}, {self.pick(known)}, {self.pick(known)} }}; "
                        f"loan_write({new}s) {{ |w| store(element(array_span(w), usize(1)), {self.pick(known)}) }}; "
                        f"let {new} = loan_read({new}s) {{ |w| read(element(array_span(w), "
                        f"usize({self.random.randrange(3)}))) }}; ")
                known.append(new)
        return out + end(known)


PLACES = {"i": "i", "j": "j", "?L.i": "i", "?L.j": "j", "?R": "r"}


def driver(claims):
    """Runs every function with many arguments, and looks whether its result is one of those that the summary names."""
    out = """#include <stdio.h>
#include "library.h"
int main(void)
{
    size_t x[6];
    unsigned seed = 1;
    for (int k = 0; k < 400; ++k) {
        for (int i = 0; i < 6; ++i) {
            seed = seed * 1103515245u + 12345u;
            x[i] = ((seed >> 16) % 9) * (k % 3 ? 1 : 97) + (size_t)i * (k & 4 ? 10 : 0);
        }
        for (int q = 0; q < 12; ++q) {
            size_t r;
"""
    for function, part, among in claims:
        out += f"            r = w{function}{PLACES[part]}(x[0], x[1], x[2], x[3], x[4], x[5], q >> 2, q & 1, q >> 1 & 1);\n"
        out += f"            if (!(r == {NONE} || {' || '.join('r == ' + PARTS[one] for one in among)}))\n"
        out += f'                return puts("{function}.{part}"), 1;\n'
    return out + "        }\n    }\n    return 0;\n}\n"


def generated(work):
    told = 0
    flags = ["-std=c17", "-O0", "-w"] + ([] if sanitizer == "none" else [f"-fsanitize={sanitizer}"])
    for seed in range(PROGRAMS):
        source = work / "source.nl"
        source.write_text(Writer(seed).text)
        code, records, error = lines(source)
        assert code == 0, (seed, error, source.read_text())
        claims = [(line["function"], relation["place"], [(one["parameter"], one["place"]) for one in relation["one_of"]])
                  for line in records if line.get("function", "").startswith(("f", "g"))
                  for relation in line["relations"] if "one_of" in relation]
        if not claims:
            continue
        told += len(claims)
        made = run(newlangc, "--emit-c-library", work / "library", source)
        assert made.returncode == 0, (seed, made.stderr)
        (work / "driver.c").write_text(driver(claims))
        built = run(cc, *flags, work / "library.c", work / "driver.c", "-o", work / "program")
        assert built.returncode == 0, (seed, built.stderr)
        ran = run(work / "program")
        assert ran.returncode == 0, (seed, ran.stdout, ran.stderr, source.read_text())
    assert told > 2 * PROGRAMS, told
    return told


with tempfile.TemporaryDirectory() as directory:
    choose(Path(directory) / "source.nl")
    loops(Path(directory) / "source.nl")
    count = generated(Path(directory))
print(f"p2596: {len(CASES) + len(SUMS)} ways to choose, and {count} results are what the summaries tell")
