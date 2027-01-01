"""One owner leaves through each edge of a tree: an arm, a return or a break.

Every leaf of a random tree hands an owner on as it is, rebuilt, changed,
initialized again or with another LifetimeDomain, or it makes a new owner, or it
ends what it has. The same tree with a HeapArray owner gives the same numbers,
with every allocation failing in turn. A leaf that leaves one duty out is
refused."""
from pathlib import Path
import random
import subprocess
import sys
import tempfile

COMMON = """fn close(s: Slot) -> u8 { match s { Empty => { u8(0) }, Full(k) => { end(k) }, } }
fn pass(s: Slot) -> Slot { s }
fn same(k: Keep) -> Keep { k }
sum Side { Left, Right, }
sum Three { One, Two, Other, }
fn side(c: bool) -> Side { if (c) { Side::Left } else { Side::Right } }
fn three(c: bool, d: bool) -> Three {
    if (c) { Three::One } else { if (d) { Three::Two } else { Three::Other } }
}
fn main() -> unit { unit }
"""
PTR = """struct Page { no: u8 }
struct Keep { at: ptr<Page>, mem: Allocation, life: LifetimeDomain }
sum Slot { Empty, Full(Keep), }
fn open(v: u8) -> Slot {
    match try_allocate_one<Page>() {
        None => { Slot::Empty },
        Some(grant) => {
            let OneBacking { allocation: mem, raw } = grant;
            let place = into_slot<Page>(raw); let life = lifetime_domain();
            let at = loan_read(life) { |s| initialize(place, Page { no: v }, s) };
            Slot::Full(Keep { at: at, mem: mem, life: life })
        },
    }
}
fn end(k: Keep) -> u8 {
    let Keep { at, mem, life } = k;
    let page = loan_read(life) { |s| let r = ref_from_ptr(read, at, s); read(r) };
    let gone = loan_exclusive_read(life) { |w| destroy(at, w) };
    let all = erase_slot<Page>(gone); finalize_domain(life); deallocate(mem, all); page@no
}
""" + COMMON
HEAP = """struct Keep { data: HeapArray<u8>, no: u8 }
sum Slot { Empty, Full(Keep), }
fn open(v: u8) -> Slot {
    match try_heap_array<u8>(usize(1)) {
        None => { Slot::Empty },
        Some(d) => { Slot::Full(Keep { data: d, no: v }) },
    }
}
fn end(k: Keep) -> u8 { let Keep { data, no } = k; release_heap(data); no }
""" + COMMON
PARTS = "let Keep { at, mem, life } = %s; "
GONE = PARTS + "let gone = loan_exclusive_read(life) { |w| destroy(at, w) }; "
NEW = "let new = loan_read(%s) { |s| initialize(%s, Page { no: u8(%d) }, s) }; "
DRIVER = """#include <stdio.h>
#include <stdlib.h>
#include "trees.h"
static long allowed = -1, live;
void *__real_malloc(size_t); void *__real_calloc(size_t, size_t); void __real_free(void *);
static int fails(void) { return allowed >= 0 && allowed-- == 0; }
void *__wrap_malloc(size_t n) { void *p = fails() ? 0 : __real_malloc(n); live += p != 0; return p; }
void *__wrap_calloc(size_t a, size_t n) { void *p = fails() ? 0 : __real_calloc(a, n); live += p != 0; return p; }
void __wrap_free(void *p) { live -= p != 0; __real_free(p); }
static void run(int id, unsigned char (*go)(bool, bool)) {
    printf("%d:", id);
    for (long fail = -1; fail < 8; ++fail)
        for (int q = 0; q < 4; ++q) {
            live = 0; allowed = fail;
            const unsigned value = go(q & 1, q >> 1);
            allowed = -1;
            if (live) { printf(" leak %ld at %ld %d\\n", live, fail, q); exit(1); }
            printf(" %u", value);
        }
    puts("");
}
int main(void) {
"""


def change(kind, how, owner, number):
    """A block that gives `owner` again with its number changed, or as it was."""
    if kind == "heap":
        return (f"let Keep {{ data, no }} = {owner}; "
                f"Keep {{ data: data, no: {'no' if how == 'parts' else f'u8({number})'} }}")
    keep = "Keep { at: at, mem: mem, life: life }"
    if how == "parts":
        return PARTS % owner + keep
    if how == "write":
        return (PARTS % owner + "loan_read(life) { |s| let w = ref_from_ptr(write, at, s); "
                f"store(w@no, u8({number})) }}; " + keep)
    if how == "root":
        return GONE % owner + NEW % ("life", "gone", number) + keep.replace("at: at", "at: new")
    return (GONE % owner + "let raw = erase_slot<Page>(gone); finalize_domain(life); "
            "let fresh = lifetime_domain(); let place = into_slot<Page>(raw); "
            + NEW % ("fresh", "place", number) + "Keep { at: new, mem: mem, life: fresh }")


class Tree:
    def __init__(self, seed, kind, wrong=False):
        self.random, self.kind, self.names = random.Random(seed), kind, 0
        self.wrong = wrong
        r = self.random
        self.owners = r.choice((1, 2))
        self.way = r.choice(("arms", "return", "break", "both"))
        self.matched = self.owners == 1 and r.random() < .5
        # A tree always has an edge that joins another one.
        body = self.node(r.choice((1, 2, 2, 3)), True)
        if self.matched:
            empty = self.leave(r.choice(("Slot::Empty", "open(u8(9))")), False)
            body = f"match s {{ Empty => {{ {empty} }}, Full(a) => {{ {body} }}, }}"
        if self.way in ("break", "both"):
            body = f"loop (i = u8(0)) {{ {body} }}"
        self.body = body

    def name(self):
        self.names += 1
        return f"v{self.names}"

    def leave(self, value, may_return=True):
        """The way that this leaf takes out of the tree."""
        chosen = self.random.random()
        if self.way == "break" or self.way == "both" and (chosen < .6 or not may_return):
            return f"break {value};"
        if self.way == "both" or self.way == "return" and may_return and chosen < .3:
            return f"return {value};"
        return value

    def leaf(self):
        r, given = self.random, None
        kept = r.choice(("a", "b", "", "new") if self.owners == 2 else ("a", "a", "", "new"))
        ends = {name: f"let e{name} = end({name}); " for name in "ab"[:self.owners] if name != kept}
        if self.wrong:
            self.wrong = False
            if r.random() < .5 and ends:
                ends.popitem()  # nobody ends this owner
            elif kept in ("a", "b"):
                ends[kept] = f"let e{kept} = end({kept}); "  # it is handed on all the same
            elif ends:
                name = next(iter(ends))
                ends[name] += f"let again = end({name}); "
        text = "".join(ends.values())
        if kept in ("a", "b"):
            how = r.choice(("", "", "call", "parts", "write", "root", "domain"))
            given = f"Slot::Full({f'same({kept})' if how == 'call' else kept})"
            number = r.randrange(20, 90)
            if how not in ("", "call"):
                name = self.name()
                text += f"let {name} = {{ {change(self.kind, how, kept, number)} }}; "
                given = f"Slot::Full({name})"
        else:
            given = f"open(u8({r.randrange(5, 9)}))" if kept else "Slot::Empty"
        if self.way in ("break", "both") and not self.matched and r.random() < .2:
            text = "if (i < u8(3)) { continue(i + u8(1)); } else { unit }; " + text
        return text + self.leave(given)

    def node(self, depth, first=False):
        r = self.random
        if depth == 0 or not first and r.random() < .2:
            return self.leaf()
        a, b = self.node(depth - 1), self.node(depth - 1)
        c = r.choice("cd")
        text = r.choice((
            f"if ({c}) {{ {a} }} else {{ {b} }}",
            f"match side({c}) {{ Left => {{ {a} }}, Right => {{ {b} }}, }}",
            f"match open(u8(4)) {{ Empty => {{ {a} }}, Full(z) => {{ let ez = end(z); {b} }}, }}",
            "match try_allocate_one<u8>() { None => { %s }, Some(grant) => { "
            "let OneBacking { allocation, raw } = grant; deallocate(allocation, raw); %s }, }" % (a, b),
            "three"))
        if text == "three":
            other = self.node(depth - 1)
            text = f"match three(c, d) {{ One => {{ {a} }}, Two => {{ {b} }}, Other => {{ {other} }}, }}"
        if self.way in ("arms", "return") and r.random() < .3:
            name = self.name()
            text = f"let {name} = {text}; " + r.choice((
                name, f"pass({name})",
                f"if (d) {{ {name} }} else {{ let x = close({name}); Slot::Empty }}"))
        return text

    def source(self, number):
        """The functions of this tree, and its entry `go` with a number."""
        formals = ["s: Slot"] if self.matched else ["a: Keep", "b: Keep"][:self.owners]
        actuals = ["open(u8(2))"] if self.matched else ["a", "b"][:self.owners]
        if self.way in ("return", "both") or self.random.random() < .5:
            functions = (f"fn f{number}({', '.join(formals)}, c: bool, d: bool) -> Slot "
                         f"{{ {self.body} }}\n")
            use = f"close(f{number}({', '.join(actuals)}, c, d))"
        else:
            functions = ""
            use = ("let s = open(u8(2)); " if self.matched else "") + f"let r = {{ {self.body} }}; close(r)"
        for name in ("ab"[:self.owners][::-1] if not self.matched else ""):
            other = "end(a)" if name == "b" else "u8(0)"
            use = (f"match open(u8({2 if name == 'a' else 3})) {{ Empty => {{ {other} }}, "
                   f"Full({name}) => {{ {use} }}, }}")
        return functions + f"export(c) fn go{number}(c: bool, d: bool) -> u8 {{ {use} }}\n"


def invoke(*argv, **options):
    return subprocess.run(argv, capture_output=True, text=True, timeout=100, **options)


def run(compiler, cc, flags, output, prelude, sources):
    """The numbers that each tree gives."""
    (output / "trees.nl").write_text(prelude + "".join(sources.values()))
    result = invoke(compiler, "--emit-c-library", output / "trees", output / "trees.nl")
    if result.returncode:
        raise SystemExit(result.stderr + prelude + "".join(sources.values()))
    calls = "".join(f"    run({number}, go{number});\n" for number in sources)
    (output / "driver.c").write_text(DRIVER + calls + "    return 0;\n}\n")
    result = invoke(cc, *flags, output / "trees.c", output / "driver.c",
                    "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", output / "trees")
    if result.returncode:
        raise SystemExit(result.stderr)
    result = invoke(output / "trees")
    if result.returncode or result.stderr:
        raise SystemExit(f"{result}")
    return dict(line.split(":") for line in result.stdout.splitlines())


def main():
    compiler, cc, sanitizer = sys.argv[1:4]
    part, parts = map(int, sys.argv[4:6])
    seeds = range(part, 120, parts)
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with tempfile.TemporaryDirectory() as name:
        output = Path(name)
        source = output / "tree.nl"
        pointers, arrays, refused = {}, {}, 0
        for seed in seeds:
            pointers[seed] = Tree(seed, "ptr").source(seed)
            text = Tree(seed, "heap").source(seed)
            source.write_text(HEAP + text)
            # Where an arm of an allocation makes a HeapArray, its own rule refuses it.
            if invoke(compiler, "--emit-c-library", output / "tree", source).returncode == 0:
                arrays[seed] = text
        numbers = run(compiler, cc, flags, output, PTR, pointers)
        expected = run(compiler, cc, flags, output, HEAP, arrays)
        if len(numbers) != len(seeds) or len(expected) < len(seeds) // 2:
            raise SystemExit(f"{len(numbers)} {len(expected)}")
        for number, values in expected.items():
            if numbers[number] != values:
                raise SystemExit(f"{number}: {values} {numbers[number]}\n{pointers[int(number)]}")
        for seed in seeds:
            source.write_text(PTR + Tree(seed, "ptr", True).source(0))
            for mode in (("--check",), ("--emit-c-library", output / "tree")):
                result = invoke(compiler, *mode, source)
                if result.returncode != 3:
                    raise SystemExit(f"wrong {seed}: {result}\n{source.read_text()}")
                refused += 1
    print(f"{len(pointers)} trees pass, {len(expected)} of them like a HeapArray; {refused} refusals")


if __name__ == "__main__":
    main()
