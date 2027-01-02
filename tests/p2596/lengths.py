"""The order of a result and the length of a span argument, and what a caller proves from that without the body (#2596).

usage: lengths.py NEWLANGC CC SANITIZER
"""
import json
import random
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:]
PROGRAMS = 120

HEAD = """struct Cut { from: usize, to: usize, tag: u8 }
sum Found { Nowhere, At(usize), Cuts(Cut), }
fn two(n: usize) -> usize { n / usize(2) }
"""
NUMBER = HEAD + """fn f(s: span<read,u8>, t: span<read,u8>, n: usize) -> usize { @body@ }
fn use(s: span<read,u8>, t: span<read,u8>, n: usize) -> u8 { let r = f(s, t, n); @use@ }
fn main() -> unit { unit }
"""
OPTION = NUMBER.replace("usize) -> usize { @body@", "usize) -> Option<usize> { @body@")
OPTION = OPTION.replace("let r = f(s, t, n);", "let o = f(s, t, n); match o { None => { u8(0) }, Some(r) => {")
OPTION = OPTION.replace("@use@ }", "@use@ }, } }")
FOUND = NUMBER.replace("usize) -> usize { @body@", "usize) -> Found { @body@")
CUT = NUMBER.replace("usize) -> usize { @body@", "usize) -> Cut { @body@")
AT = "read(element(s, r))"
UP_TO = "let w = subspan(s, usize(0), r); u8(0)"
SEARCH = ("loop (i = usize(0)) {{ if (i < len(s)) {{ if (read(element(s, i)) == u8(7)) {{ break {0}; }} else {{ continue(i + usize(1)); }} }}"
          " else {{ break {1}; }} }}")
ARMS = "match r { Nowhere => { u8(0) }, At(k) => { @at@ }, Cuts(c) => { @cuts@ }, }"


def arms(at="u8(0)", cuts="u8(0)"):
    return ARMS.replace("@at@", at).replace("@cuts@", cuts)


CASES = [  # the program, the body of `f`, what the caller needs, and what decides the caller, or NULL if that is not true
    (NUMBER, "if (n < len(s)) { n } else { len(s) }", UP_TO, "summaries"),
    (NUMBER, "if (n < len(s)) { n } else { len(s) }", AT, None),
    (NUMBER, "if (n < len(s)) { n } else { len(t) }", UP_TO, None),
    (NUMBER, "if (n < len(t)) { n } else { len(t) }", UP_TO, None),
    # Both ways out have to keep it.
    (NUMBER, "if (usize(9) < n) { return n; } else { unit }; if (n < len(s)) { n } else { len(s) }", UP_TO, None),
    (NUMBER, "if (n < len(s)) { return n; } else { unit }; len(s)", UP_TO, "summaries"),
    # A Break out of the last loop is a way out, and one out of another loop is not.
    (NUMBER, SEARCH.format("i", "i"), UP_TO, "summaries"),
    (NUMBER, SEARCH.format("i", "i"), AT, None),
    (NUMBER, SEARCH.format("i", "i + n"), UP_TO, None),
    (NUMBER, SEARCH.format("i", "len(t)"), UP_TO, None),
    (NUMBER, "let k = " + SEARCH.format("i", "i") + "; k + n", UP_TO, None),
    (OPTION, SEARCH.format("Option<usize>::Some(i)", "Option<usize>::None"), AT, "summaries"),
    (OPTION, SEARCH.format("Option<usize>::Some(i)", "Option<usize>::Some(i)"), AT, None),
    (OPTION, SEARCH.format("Option<usize>::Some(i)", "Option<usize>::Some(usize(0))"), AT, None),
    (OPTION, "if (n < len(t)) { Option<usize>::Some(n) } else { Option<usize>::None }", AT, None),
    # Each variant and each member has an order of its own.
    (FOUND, "if (n < len(s)) { return Found::At(n); } else { unit }; Found::Nowhere", arms(at="read(element(s, k))"), "summaries"),
    (FOUND, "if (n < len(s)) { Found::At(n) } else { Found::Nowhere }", arms(at="read(element(s, k))"), "bodies"),
    (FOUND, "if (n < len(t)) { Found::At(n) } else { Found::Nowhere }", arms(at="read(element(s, k))"), None),
    (FOUND, "if (n < len(s)) { Found::At(n) } else { Found::Cuts(Cut { from: n, to: n, tag: u8(1) }) }",
     arms(cuts="read(element(s, c@from))"), None),
    (CUT, "if (n < len(s)) { return Cut { from: n, to: len(s), tag: u8(1) }; } else { unit }; Cut { from: usize(0), to: len(s), tag: u8(2) }",
     "let w = subspan(s, usize(0), r@to); u8(0)", "summaries"),
    (CUT, "if (n < len(s)) { Cut { from: n, to: len(s), tag: u8(1) } } else { Cut { from: usize(0), to: n, tag: u8(2) } }",
     "let w = subspan(s, usize(0), r@to); u8(0)", None),
    (CUT, "if (n < len(s)) { return Cut { from: n, to: len(t), tag: u8(1) }; } else { unit }; Cut { from: usize(0), to: len(t), tag: u8(2) }",
     "let w = subspan(s, usize(0), r@from); u8(0)", "summaries"),
]
# A byte is a value like a number.
BYTE = HEAD + """fn keep(b: byte) -> byte { b }
fn use(b: byte) -> u8 { let k = keep(b); u8(k) }
fn main() -> unit { unit }
"""
# These names are free for a function, and then the told body does not use them. The rest is still told.
OWN = [NUMBER.replace("fn two(", own + "fn two(").replace("@body@", body).replace("@use@", use) for own, body, use in (
    ("fn assert(b: u8) -> u8 { b }\n", "if (n < len(s)) { n } else { len(s) }", "let k = n - r; u8(0)"),
    ("fn len(x: u8) -> u8 { x }\n", "usize(0)", "let k = usize(5) - r; u8(0)"))]
# A name of one letter is a function like any other one.
NAMED = HEAD + """fn c(n: usize) -> usize { n }
fn use(s: span<read,u8>, n: usize) -> u8 { if (n < len(s)) { let r = c(n); read(element(s, r)) } else { u8(0) } }
fn main() -> unit { unit }
"""


def run(*command):
    return subprocess.run(list(map(str, command)), capture_output=True, text=True)


def lines(source):
    result = run(newlangc, "--audit-summaries", source)
    found = [json.loads(line) for line in result.stdout.splitlines()]
    assert not any("SUMMARY-WRONG" in line for line in found), (result.stdout, source.read_text())
    return result.returncode, found, result.stderr


def callers(source):
    for text, body, use, decided in [*CASES, *((text, "", "", "summaries") for text in OWN), (BYTE, "", "", "summaries"), (NAMED, "", "", "summaries")]:
        source.write_text(text.replace("@body@", body).replace("@use@", use))
        code = run(newlangc, "--check", source).returncode
        assert code == (0 if decided else 3), (body, use, code)
        made = {line["definition"]: line for line in lines(source)[1] if "definition" in line}
        assert not decided or made["use"]["decided"] == decided, (body, use, made)


class Writer:
    """One random function of two spans, which mixes their lengths and other numbers."""

    def __init__(self, seed):
        self.random, self.names = random.Random(seed), 0
        # Most functions are about one of the spans, or their summaries would tell nothing.
        self.near = self.random.choice([0.5, 0.95, 0.95])
        result = self.random.choice(["usize", "Option<usize>", "Cut"])
        self.parts = {"usize": ["."], "Option<usize>": ["?Some"], "Cut": ["from", "to"]}[result]
        self.result = result
        self.text = HEAD + f"fn f(s: span<read,u8>, t: span<read,u8>, n: usize, k: usize) -> {result} {{ {self.body()} }}\n"
        take = {"?Some": "match r { None => { usize(987654) }, Some(x) => { x }, }", ".": "r"}
        for i, part in enumerate(self.parts):
            self.text += f"""export(c) fn w{i}(x: usize, y: usize, n: usize, k: usize) -> usize {{
    let a = Array<u8,6> {{ u8(1), u8(7), u8(0), u8(2), u8(7), u8(3) }}; let b = Array<u8,6> {{ u8(2), u8(3), u8(7), u8(0), u8(1), u8(7) }};
    if (usize(6) < x || usize(6) < y) {{ usize(0) }} else {{ loan_read(a) {{ |p| let s = subspan(array_span(p), usize(0), x);
        loan_read(b) {{ |q| let t = subspan(array_span(q), usize(0), y); let r = f(s, t, n, k); {take.get(part, f'r@{part}')} }} }} }} }}
"""
        self.text += "fn main() -> unit { unit }\n"

    def name(self):
        self.names += 1
        return f"v{self.names}"

    def span(self):
        return "s" if self.random.random() < self.near else "t"

    def end(self, known):
        one, two = (self.random.choice(known[2:] or known) for _ in range(2))
        if self.result == "usize":
            return one
        if self.result == "Cut":
            return f"Cut {{ from: {one}, to: {two}, tag: u8(3) }}"
        return self.random.choice([f"Option<usize>::Some({one})"] * 4 + ["Option<usize>::None"])

    def truth(self, known):
        low, high = self.random.choice(known), self.random.choice(known + [f"len({self.span()})"] * 4)
        return f"{low} {self.random.choice(['<', '<', '<='])} {high}"

    def value(self, known, depth=0):
        way = self.random.random()
        if depth == 0 and way < self.near - 0.45:
            one, span = self.random.choice(known), self.span()
            return f"if ({one} < len({span})) {{ {one} }} else {{ {self.random.choice([f'len({span})', 'usize(0)'])} }}"
        if way < 0.3 or depth > 1:
            return self.random.choice(known + ["len(s)", "len(t)", "usize(0)", "usize(3)"])
        if way < 0.4:
            return f"{self.random.choice(known)} / usize(2)"
        if way < 0.5:
            return f"two({self.random.choice(known)})"
        return f"if ({self.truth(known)}) {{ {self.value(known, depth + 1)} }} else {{ {self.value(known, depth + 1)} }}"

    def body(self):
        known, out = ["n", "k"], ""
        for _ in range(self.random.randrange(3)):
            new, way = self.name(), self.random.random()
            if way < 0.6:
                out += f"let {new} = {self.value(known)}; "
                known.append(new)
            elif way < 0.8:
                out += f"if ({self.truth(known)}) {{ return {self.end(known)}; }} else {{ unit }}; "
            else:
                out += self.loop(known, lambda names: self.random.choice(names), f"let {new} = ") + "; "
                known.append(new)
        if self.random.random() < 0.5:
            return out + self.loop(known, self.end, "")
        return out + self.end(known)

    def loop(self, known, end, start):
        at, over = self.name(), self.span()
        names = known + [at] * 2 * len(known)
        return (f"{start}loop ({at} = usize(0)) {{ if ({at} < len({over})) {{ if (read(element({over}, {at})) == u8(7)) {{ break {end(names)}; }} "
                f"else {{ continue({at} + usize(1)); }} }} else {{ break {end(names)}; }} }}")


def driver(claims):
    """Runs the function with many arguments, and looks whether its result keeps what the summary tells."""
    checks = "".join(f"        r = w{part}(x, y, n, k);\n        if (r != 987654 && !(r {order} {'x' if span == 's' else 'y'}))\n"
                     f'            return puts("{part} {order} {span}"), 1;\n' for part, order, span in claims)
    return ("""#include <stdio.h>
#include "library.h"
int main(void)
{
    size_t r;
    for (size_t x = 0; x < 7; ++x)
    for (size_t y = 0; y < 7; ++y)
    for (size_t n = 0; n < 9; ++n)
    for (size_t k = 0; k < 9; ++k) {
""" + checks + "    }\n    return 0;\n}\n")


def generated(work):
    told = 0
    flags = ["-std=c17", "-O0", "-w"] + ([] if sanitizer == "none" else [f"-fsanitize={sanitizer}"])
    for seed in range(PROGRAMS):
        source, writer = work / "source.nl", Writer(seed)
        source.write_text(writer.text)
        code, records, error = lines(source)
        assert code == 0, (seed, error, writer.text)
        claims = []
        for relation in next(line for line in records if line.get("function") == "f")["relations"]:
            for key, order in (("below_length", "<"), ("at_most_length", "<=")):
                claims += [(writer.parts.index(relation["place"]), order, span) for span in relation.get(key, [])]
        if not claims:
            continue
        told += len(claims)
        made = run(newlangc, "--emit-c-library", work / "library", source)
        assert made.returncode == 0, (seed, made.stderr)
        (work / "driver.c").write_text(driver(claims))
        built = run(cc, *flags, work / "library.c", work / "driver.c", "-o", work / "program")
        assert built.returncode == 0, (seed, built.stderr)
        ran = run(work / "program")
        assert ran.returncode == 0, (seed, ran.stdout, ran.stderr, writer.text)
    assert told > PROGRAMS // 4, told
    return told


with tempfile.TemporaryDirectory() as directory:
    callers(Path(directory) / "source.nl")
    count = generated(Path(directory))
print(f"p2596: {len(CASES)} ways to keep below a length, and {count} results are what the summaries tell")
