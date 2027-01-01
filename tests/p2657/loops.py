"""A loop whose parameters are owners that each continue keeps, changes, swaps,
replaces or ends.

The same loop with an owner that is only a number gives the same numbers, with
every allocation failing in turn. A loop that ends an owner twice, leaves one
or reads through a pointer from before the change is refused."""
from pathlib import Path
import random
import sys
import tempfile

from edges import COMMON, PTR, change, invoke, run

NUMBER = """struct Page { no: u8 }
struct Keep { no: u8 }
sum Slot { Empty, Full(Keep), }
fn open(v: u8) -> Slot {
    match try_allocate_one<Page>() {
        None => { Slot::Empty },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant; deallocate(allocation, raw);
            Slot::Full(Keep { no: v })
        },
    }
}
fn end(k: Keep) -> u8 { k@no }
""" + COMMON
STALE = ("let Keep { at, mem, life } = %s; let old = at; let gone = loan_exclusive_read(life) "
         "{ |w| destroy(at, w) }; let next = loan_read(life) { |s| initialize(gone, "
         "Page { no: u8(1) }, s) }; let seen = loan_read(life) { |s| let r = ref_from_ptr(read, "
         "old, s); read(r@no) }; let %s = Keep { at: next, mem: mem, life: life }; ")


class Loop:
    def __init__(self, seed, kind, wrong=None):
        self.random, self.kind, self.wrong, self.names = random.Random(seed), kind, wrong, 0
        # A parameter is a whole owner, or a sum that may have none.
        self.whole = [self.random.random() < .5 for _ in range(self.random.choice((1, 1, 2)))]
        self.way = self.random.choice(("break", "return"))

    def name(self):
        self.names += 1
        return f"v{self.names}"

    def leaf(self, owners, again):
        """Hand owners to the next turn, or the first of them out, and end the rest."""
        r, owners, text, given, wrong = self.random, dict(owners), "", [], self.wrong
        for whole in self.whole if again else [False]:
            chosen = r.choice([name for name in owners if owners[name] or not whole]
                              + ([] if whole else ["", "new"]) or [None])
            if chosen is None:  # no whole owner is left for this parameter
                self.wrong = wrong
                return self.leaf(self.entry, False)
            if chosen in ("", "new"):
                given.append(f"open(u8({r.randrange(5, 9)}))" if chosen else "Slot::Empty")
                continue
            full = owners.pop(chosen)
            if full and r.random() < .6:
                how, number = r.choice(("parts", "write", "root", "domain")), r.randrange(20, 90)
                name = self.name()
                if self.wrong == "stale":
                    self.wrong = None
                    text += STALE % (chosen, name)
                elif self.kind == "number":
                    made = f"{chosen}@no" if how == "parts" else f"u8({number})"
                    text += f"let {name} = Keep {{ no: {made} }}; "
                else:
                    text += f"let {name} = {{ {change('ptr', how, chosen, number)} }}; "
                chosen = name
            given.append(chosen if whole or not full else f"Slot::Full({chosen})")
        for name, full in owners.items():
            if self.wrong == "left":
                self.wrong = None
                continue
            text += f"let e{name} = {'end' if full else 'close'}({name}); "
            if self.wrong == "twice":
                self.wrong = None
                text += f"let f{name} = {'end' if full else 'close'}({name}); "
        if again:
            return text + f"continue({', '.join(given)}, i + u8(1));"
        return text + f"{self.way} {given[0]};"

    def node(self, owners, depth, again):
        r = self.random
        self.entry = owners
        sums = [name for name, full in owners.items() if not full]
        if depth == 0:
            return self.leaf(owners, again and r.random() < .7)
        shape = r.choice(("if", "side", "match", "match", "open"))
        if shape == "match" and sums:
            name, inside = r.choice(sums), self.name()
            rest = {key: full for key, full in owners.items() if key != name}
            return (f"match {name} {{ Empty => {{ {self.node(rest, depth - 1, again)} }}, "
                    f"Full({inside}) => {{ {self.node({**rest, inside: True}, depth - 1, again)} }}, }}")
        if shape == "open" and len(owners) < 3:
            name = self.name()
            return f"let {name} = open(u8({r.randrange(5, 9)})); " + self.node(
                {**owners, name: False}, depth - 1, again)
        a, b = self.node(owners, depth - 1, again), self.node(owners, depth - 1, again)
        if shape == "if":
            return f"if ({r.choice('cd')}) {{ {a} }} else {{ {b} }}"
        return f"match side({r.choice('cd')}) {{ Left => {{ {a} }}, Right => {{ {b} }}, }}"

    def source(self, number):
        """The function of this loop, and its entry `go` with a number."""
        owners = {name: whole for name, whole in zip(("p", "q"), self.whole)}
        last = self.node(owners, 1, False)
        body = self.node(owners, self.random.choice((1, 2, 3)), True)
        formals = ", ".join(f"{name}: {'Keep' if whole else 'Slot'}"
                            for name, whole in zip("ab", self.whole))
        starts = ", ".join(f"{name} = {given}" for name, given in zip(owners, "ab"))
        text = (f"fn f{number}({formals}, c: bool, d: bool) -> Slot {{ loop ({starts}, i = u8(0)) "
                f"{{ if (i >= u8(3)) {{ {last} }} else {{ unit }}; {body} }} }}\n")
        use = f"close(f{number}({', '.join('ab'[:len(self.whole)])}, c, d))"
        for name, whole in reversed(list(zip("ab", self.whole))):
            value = f"open(u8({2 if name == 'a' else 3}))"
            if whole:
                other = "u8(0)" if name == "a" else "end(a)" if self.whole[0] else "close(a)"
                use = f"match {value} {{ Empty => {{ {other} }}, Full({name}) => {{ {use} }}, }}"
            else:
                use = f"let {name} = {value}; {use}"
        return text + f"export(c) fn go{number}(c: bool, d: bool) -> u8 {{ {use} }}\n"


def main():
    compiler, cc, sanitizer = sys.argv[1:4]
    part, parts = map(int, sys.argv[4:6])
    seeds = range(part, 100, parts)
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with tempfile.TemporaryDirectory() as name:
        output = Path(name)
        owners = {seed: Loop(seed, "ptr").source(seed) for seed in seeds}
        plain = {seed: Loop(seed, "number").source(seed) for seed in seeds}
        numbers = run(compiler, cc, flags, output, PTR, owners)
        expected = run(compiler, cc, flags, output, NUMBER, plain)
        for number, values in expected.items():
            if numbers[number] != values:
                raise SystemExit(f"{number}: {values} {numbers[number]}\n{owners[int(number)]}")
        source, refused = output / "loop.nl", 0
        for seed in seeds:
            loop = Loop(seed, "ptr", ("left", "twice", "stale")[seed % 3])
            source.write_text(PTR + loop.source(0))
            if loop.wrong:
                continue  # this loop has no place for the mistake
            for mode in (("--check",), ("--emit-c-library", output / "loop")):
                result = invoke(compiler, *mode, source)
                if result.returncode != 3:
                    raise SystemExit(f"wrong {seed}: {result}\n{source.read_text()}")
            refused += 1
        if len(numbers) != len(seeds) or refused < len(seeds) // 2:
            raise SystemExit(f"{len(numbers)} {refused}")
    print(f"{len(numbers)} loops pass like their numbers; {refused} are refused")


if __name__ == "__main__":
    main()
