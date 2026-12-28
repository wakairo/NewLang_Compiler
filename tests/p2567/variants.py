"""A sum of 64 variants is checked as one of a few, and its C does what the source says (#2567).

usage: variants.py NEWLANGC CC

What a value never is takes one bit for each variant. A set of 32 bits would let variant 34 stand
for variant 2, and a joined payload would lose the edge that brings its largest value."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, compiler = sys.argv[1:3]
COUNT = 64
ALL = range(1, COUNT + 1)
# The variants that hold an array in the sum of owners: some that share a bit of 32, and the last.
OWNERS = 1, 2, 33, 34, 64
# Each call checks the function again, so only these are called apart.
CALLED = 1, 2, 3, 32, 33, 34, 35, 63


def arms(text, special=()):
    """One arm for each variant. `special` maps a variant to the text of its own arm."""
    special = dict(special)
    return "\n".join(f"        A{i}(p) => {{ {special.get(i, text).replace('#', str(i))} }}," for i in ALL)


def choose(name, make):
    """A chain of choices on `c`, which ends with the last variant."""
    lines = [f"    let {name}{COUNT} = {make(COUNT)};"]
    lines += [f"    let {name}{i} = if (c == u32({i})) {{ {make(i)} }} else {{ {name}{i + 1} }};"
              for i in reversed(ALL[:-1])]
    return "\n".join(lines) + "\n"


OP = "sum Op { " + ", ".join(f"A{i}(u32)" for i in ALL) + " }\n"
OWNER = "sum Own { " + ", ".join(f"A{i}({'HeapArray<u8>' if i in OWNERS else 'u32'})" for i in ALL) + " }\n"

# `run` joins all the variants. `turns` carries one around a loop, `apart` hands one to a function.
GOOD = OP + f"""fn weigh(o: Op) -> u32 {{
    match o {{
{arms("if (p < u32(1000)) { p * u32(#) } else { u32(#) }")}
    }}
}}
export(c) fn run(c: u32, x: u32) -> u32 {{
{choose("o", lambda i: f"Op::A{i}(x)")}    match o1 {{
{arms("if (p < u32(1000)) { p + u32(#) } else { u32(#) }")}
    }}
}}
export(c) fn turns(n: u32) -> u32 {{
    loop (i = u32(0), o = Op::A1(u32(0))) {{
        if (i >= n) {{ break weigh(o); }} else {{ unit }};
        if (i == u32(200)) {{ break u32(7777); }} else {{ unit }};
        let next = match o {{
{arms("Op::A1(p)", {i: f"Op::A{i % COUNT + 1}(i)" for i in ALL})}
        }};
        continue(i + u32(1), next);
    }}
}}
export(c) fn apart(x: u32) -> u32 {{
    let first = weigh(Op::A2(x));
    let second = weigh(Op::A34(x));
    if (first < u32(100000)) {{ if (second < u32(100000)) {{ first + second }} else {{ first }} }} else {{ second }}
}}
"""


def own(end):
    """Fill an array, put it into the variant that `c` names, and take the sum apart."""
    make = "\n".join(
        f"    if (c == u32({i})) {{ return empty(Own::A{i}({'a' if i in OWNERS else 'keep(a)'})); }} else {{ unit }};"
        for i in CALLED)
    return OWNER + f"""fn keep(a: HeapArray<u8>) -> u32 {{ release_heap(a); u32(500) }}
fn empty(o: Own) -> u32 {{
    match o {{
{arms("if (p < u32(1000)) { p + u32(#) } else { u32(0) }",
      {i: f"{end(i)}u32({i})" for i in OWNERS})}
    }}
}}
export(c) fn own(c: u32) -> u32 {{
    let a = match try_heap_array<u8>(usize(3)) {{ None => {{ return u32(9999); }}, Some(got) => {{ got }}, }};
{make}
    empty(Own::A{COUNT}(a))
}}
"""


def joined(low, other, first, second):
    """`A<low>` comes from two edges, one of which a choice with `A<other>` has already met."""
    grow = arms("u32(0)", {low: "p + u32(1)"})
    return OP + f"""export(c) fn run(c: u32, x: u32) -> u32 {{
    let a = if (c == u32(0)) {{ Op::A{low}({first}) }} else {{ Op::A{other}({second}) }};
    let o = if (c == u32(1)) {{ Op::A{low}(u32(1)) }} else {{ a }};
    match o {{
{grow}
    }}
}}
"""


def alike(i, second):
    """Two calls that only the payload of `A<i>` tells apart. The first one leaves an answer."""
    return OP + f"""fn grown(o: Op) -> u32 {{
    match o {{
{arms("u32(0)", {i: "p"})}
    }}
}}
export(c) fn run(c: u32, x: u32) -> u32 {{
    let q = x % u32(9);
    let a = if (c == u32(1)) {{ Op::A{i}(q) }} else {{ Op::A1(u32(1)) }};
    let b = if (c == u32(1)) {{ Op::A{i}({second}) }} else {{ Op::A1(u32(1)) }};
    let first = grown(a);
    grown(b) + u32(1)
}}
"""


# What each definition tells of its result, for the pairs that it can return.
PAIRS = (3, 34), (34, 3), (2, 33), (2, 34), (1, 64)
TOLD = OP + "".join(f"""fn pick{k}(c: u32) -> Op {{
    if (c == u32(0)) {{ Op::A{a}(u32(1)) }} else {{ Op::A{b}(u32(2)) }}
}}
export(c) fn first{k}() -> u32 {{
    match pick{k}(u32(0)) {{
{arms("p")}
    }}
}}
export(c) fn second{k}() -> u32 {{
    match pick{k}(u32(1)) {{
{arms("p")}
    }}
}}
""" for k, (a, b) in enumerate(PAIRS))


def summaries(work):
    """The absent variants that a summary names are right, and no call denies them."""
    path = work / "told.nl"
    path.write_text(TOLD)
    ran = subprocess.run([newlangc, "--audit-summaries", path], capture_output=True, text=True)
    assert ran.returncode == 0, (ran.returncode, ran.stderr, ran.stdout[-2000:])
    told = {}
    for line in map(json.loads, ran.stdout.splitlines()):
        for relation in line.get("relations", ()):
            if relation["place"] == "." and "absent_variants" in relation:
                told[line["function"]] = relation["absent_variants"]
    everything = (1 << COUNT) - 1
    assert told == {f"pick{k}": everything & ~(1 << a - 1 | 1 << b - 1) for k, (a, b) in enumerate(PAIRS)}, told


def check(work, name, source, code=None, line=None):
    path = work / f"{name}.nl"
    path.write_text(source)
    ran = subprocess.run([newlangc, "--check", path], capture_output=True, text=True)
    if code is None:
        assert ran.returncode == 0, (name, ran.stderr)
        return
    assert ran.returncode == 3 and f"[{code}]" in ran.stderr, (name, ran.returncode, ran.stderr)
    if line:
        at = source[:source.index(line)].count("\n") + 1
        assert f"{name}.nl:{at}:" in ran.stderr, (name, at, ran.stderr)


HARNESS = """#include "good.h"
#include "own.h"
#include <stdio.h>
#include <stdlib.h>
static int live, fail;
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void __real_free(void *);
void *__wrap_malloc(size_t n) { if (fail) return NULL; ++live; return __real_malloc(n); }
void *__wrap_calloc(size_t n, size_t m) { if (fail) return NULL; ++live; return __real_calloc(n, m); }
void __wrap_free(void *p) { live -= p != NULL; __real_free(p); }
int main(void) {
    static char text[4096];
    setvbuf(stdout, text, _IOFBF, sizeof(text));
    for (unsigned c = 0; c <= 65; ++c)
        printf("%u %u\\n", (unsigned)run(c, 7), (unsigned)run(c, 4294967295u));
    for (unsigned n = 0; n <= 130; ++n)
        printf("%u\\n", (unsigned)turns(n));
    printf("%u %u\\n", (unsigned)apart(3), (unsigned)apart(5000));
    for (unsigned c = 0; c <= 65; ++c) {
        const int before = live;
        const unsigned answer = (unsigned)own(c);
        printf("%u %d\\n", answer, live - before);
    }
    fail = 1;
    const unsigned none = (unsigned)own(1);
    fail = 0;
    printf("%u\\n", none);
    return 0;
}
"""


def answers():
    def variant(c):
        return c if 1 <= c <= COUNT else COUNT

    for c in range(66):
        yield from (7 + variant(c), variant(c))
    for n in range(131):
        yield 0 if n == 0 else (n - 1) * (n % COUNT + 1)
    yield from (3 * 2 + 3 * 34, 2 + 34)
    for c in range(66):
        held = c if c in CALLED else COUNT
        yield from (held if held in OWNERS else 500 + held, 0)
    yield 9999


def release(_):
    return "release_heap(p); "


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    for name, source in ("good", GOOD), ("own", own(release)):
        check(work, name, source)
        subprocess.run([newlangc, "--emit-c-library", work / name, work / f"{name}.nl"], check=True)
    (work / "run.c").write_text(HARNESS)
    subprocess.run([compiler, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", "-Wl,--wrap=malloc",
                    "-Wl,--wrap=calloc", "-Wl,--wrap=free", "-o", work / "run", work / "run.c", work / "good.c",
                    work / "own.c"], check=True)
    found = subprocess.run([work / "run"], check=True, capture_output=True, text=True).stdout.split()
    expected = [str(answer) for answer in answers()]
    assert found == expected, [pair for pair in zip(found, expected) if pair[0] != pair[1]][:5]

    summaries(work)
    refused = 0
    for i in (1, 2, 33, 34, 64):
        # A match without this arm, an arm that can overflow, and an arm that forgets its array.
        whole = f"        A{i}(p) => {{ if (p < u32(1000)) {{ p + u32({i}) }} else {{ u32({i}) }} }},\n"
        assert GOOD.count(whole) == 1
        check(work, f"missing-{i}", GOOD.replace(whole, ""), "P6-EXHAUSTIVENESS")
        check(work, f"grows-{i}", GOOD.replace(whole, f"        A{i}(p) => {{ p + u32(1) }},\n"),
              "INTEGER-ARITHMETIC-PRECISION", f"A{i}(p) => {{ p + u32(1) }}")
        check(work, f"forgets-{i}", own(lambda v, i=i: "" if v == i else release(v)), "P5-SCOPE-OBLIGATION")
        check(work, f"twice-{i}", own(lambda v, i=i: release(v) * (2 if v == i else 1)), "P3-USE-AFTER-CONSUME")
        refused += 4
    for i in (2, 32, 33, 34, 40, 64):
        check(work, f"alike-{i}", alike(i, "q"))
        check(work, f"apart-{i}", alike(i, "x"), "INTEGER-ARITHMETIC-PRECISION", "grown(b) + u32(1)")
        refused += 1
    for low, other in (2, 3), (34, 3), (2, 35), (34, 35), (1, 64), (64, 1), (1, 33), (33, 1), (32, 64), (64, 32):
        check(work, f"small-{low}-{other}", joined(low, other, "u32(5)", "x"))
        check(work, f"large-{low}-{other}", joined(low, other, "x", "u32(0)"), "INTEGER-ARITHMETIC-PRECISION",
              f"A{low}(p) => {{ p + u32(1) }}")
        refused += 1
print(f"{len(expected)} answers of sums with {COUNT} variants, {refused} programs refused")
