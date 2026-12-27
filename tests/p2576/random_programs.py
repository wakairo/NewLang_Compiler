"""Random programs over the bytes of two backings, and an evaluator of their own.

The evaluator knows nothing of proofs. It runs a program for every input of
`INPUTS` and stops at a byte outside a backing or one that nothing wrote. A
program with such an input must be refused; an accepted one returns, for every
input, the number that the evaluator found.
"""

from itertools import count
import random


TYPES = (("Small", 1, "struct Small { x: u8 }"), ("Word", 4, "struct Word { x: u32 }"),
         ("Pair", 8, "struct Pair { x: u32, y: u8 }"))
INPUTS = [(k, m, c) for k in (0, 1, 2, 3, 4, 7, 8, 2**63) for m in (0, 1, 2, 3, 4, 7, 8, 2**64 - 1) for c in (0, 1)]


class Wrong(Exception):
    """The program uses a byte that it must not use."""


class Stopped(Exception):
    """An assert ended the program before any wrong use."""


class Program:
    def __init__(self, seed):
        self.random = random.Random(seed)
        self.names = count()
        self.type = {"s": self.random.choice(TYPES[1:]), "d": self.random.choice(TYPES)}
        self.size = {name: kind[1] for name, kind in self.type.items()}
        self.body = self.start() + self.block(["k", "m"], 0, False)

    # Statements are tuples; an offset is a number, a name or `len_s`/`len_d`.
    def start(self):
        pick, body = self.random, []
        for name in "km":
            if pick.random() < .75:
                body.append(("assert", name, pick.choice([1, 2, 4, "len_s", "len_d"])))
        if pick.random() < .5:
            place = pick.choice("sd")
            body += [("write", place, at, pick.randrange(256)) for at in range(self.size[place])]
        return body

    def offset(self, names, size):
        pick = self.random
        if pick.random() < .45:
            return pick.choice(names)
        return pick.choice([0, 1, 2, 3, size - 1, size - 1] + ([size] if pick.random() < .15 else []))

    def statement(self, names, depth, looped):
        pick, kind = self.random, self.random.random()
        place = pick.choice("ssd")
        size = self.size[place]
        if kind < .36 or (kind >= .93 and (looped or depth == 3)):
            return "write", place, self.offset(names, size), pick.randrange(1, 256)
        if kind < .56:
            return "read", place, self.offset(names, size)
        if kind < .70:
            source = pick.choice("ssd")
            return ("copy", place, self.near(names, size), source, self.near(names, self.size[source]),
                    pick.choice([0, 1, 1, 2, 3, min(size, self.size[source])])
                    if pick.random() < .8 else pick.choice(names))
        if kind < .78:
            return "let", f"j{next(self.names)}", pick.choice(names)
        if kind < .93 and depth < 3:
            below = [(name, "<", pick.choice([1, 2, 3, 4, "len_s", "len_d"])) for name in names]
            test = pick.choice(["c", *below, *below, *((name, "==", pick.choice(names)) for name in names)])
            return "if", test, self.block(names, depth + 1, looped), self.block(names, depth + 1, looped)
        if kind < .93:
            return "read", place, self.offset(names, size)
        index = f"i{next(self.names)}"
        return "loop", index, pick.choice([f"len_{place}", 1, 2, 3]), self.block([*names, index], depth + 1, True)

    def near(self, names, size):
        return self.random.choice([0, 0, 1, 2]) if self.random.random() < .7 else self.offset(names, size)

    def block(self, names, depth, looped):
        names, body = list(names), []
        for _ in range(self.random.choice([1, 1, 2, 2, 3]) if depth else self.random.randrange(2, 8)):
            body.append(self.statement(names, depth, looped))
            if body[-1][0] == "let":
                names.append(body[-1][1])
        return body

    def text(self):
        self.names = count()
        kinds = "\n".join(kind[2] for kind in TYPES)
        return f"""{kinds}
export(c) fn work(k: usize, m: usize, c: bool) -> u32 {{
    let sum = u32(0);
    match try_allocate_one<{self.type["s"][0]}>() {{ None => {{ unit }}, Some(one) => {{
        let OneBacking {{ allocation, raw }} = one;
        match try_allocate_one<{self.type["d"][0]}>() {{ None => {{ unit }}, Some(other) => {{
            let OneBacking {{ allocation: allocation2, raw: raw2 }} = other;
            loan_read(raw) {{ |s| loan_read(raw2) {{ |d|
{self.lines(self.body, " " * 16)}                unit
            }} }};
            deallocate(allocation2, raw2);
            unit
        }}, }};
        deallocate(allocation, raw);
        unit
    }}, }};
    loan_read(sum) {{ |r| read(r) }}
}}
"""

    def lines(self, body, pad):
        def at(x):
            return f"usize({x})" if isinstance(x, int) else f"storage_len({x[4:]})" if x[:4] == "len_" else x

        out = []
        for op, *x in body:
            n = next(self.names)
            if op == "write":
                out.append(f"storage_write_byte({x[0]}, {at(x[1])}, byte(u8({x[2]})));")
            elif op == "read":
                out += [f"let v{n} = storage_read_byte({x[0]}, {at(x[1])});",
                        f"let x{n} = u8(v{n});", f"let w{n} = u32(x{n});",
                        f"let a{n} = loan_read(sum) {{ |r| read(r) }};",
                        f"let b{n} = a{n} % u32(65521);", f"let e{n} = b{n} * u32(31);",
                        f"loan_write(sum) {{ |w| store(w, e{n} + w{n}) }};"]
            elif op == "copy":
                out.append(f"copy_raw_bytes({x[0]}, {at(x[1])}, {x[2]}, {at(x[3])}, {at(x[4])});")
            elif op == "let":
                out.append(f"let {x[0]} = {x[1]};")
            elif op == "assert":
                out += [f"let l{n} = {at(x[1])};", f"assert({x[0]} < l{n});"]
            elif op == "if":
                test = "c" if x[0] == "c" else f"{x[0][0]} {x[0][1]} {at(x[0][2])}"
                out.append(f"if ({test}) {{\n{self.lines(x[1], pad + '    ')}{pad}    unit\n{pad}}} else {{\n"
                           f"{self.lines(x[2], pad + '    ')}{pad}    unit\n{pad}}};")
            else:
                out.append(f"let z{n} = loop ({x[0]} = usize(0)) {{ if ({x[0]} < {at(x[1])}) {{\n"
                           f"{self.lines(x[2], pad + '    ')}{pad}    continue({x[0]} + usize(1));\n"
                           f"{pad}}} else {{ break {x[0]}; }} }};")
        return "".join(f"{pad}{line}\n" for line in out)

    def value(self, k, m, c):
        """The number that `work` returns, or None if an assert stops it."""
        bytes_of = {name: [None] * size for name, size in self.size.items()}
        now = {"k": k, "m": m, "len_s": self.size["s"], "len_d": self.size["d"]}
        total = 0

        def at(x):
            return now[x] if isinstance(x, str) else x

        def run(body):
            nonlocal total
            for op, *x in body:
                if op in ("write", "read"):
                    place, offset = bytes_of[x[0]], at(x[1])
                    if offset >= len(place):
                        raise Wrong(f"{op} outside")
                    if op == "write":
                        place[offset] = x[2]
                    elif place[offset] is None:
                        raise Wrong("read of an unwritten byte")
                    else:
                        total = total % 65521 * 31 + place[offset]
                elif op == "copy":
                    target, source, size = at(x[1]), at(x[3]), at(x[4])
                    if target + size > len(bytes_of[x[0]]) or source + size > len(bytes_of[x[2]]):
                        raise Wrong("copy outside")
                    bytes_of[x[0]][target:target + size] = bytes_of[x[2]][source:source + size]
                elif op == "let":
                    now[x[0]] = now[x[1]]
                elif op == "assert":
                    if now[x[0]] >= at(x[1]):
                        raise Stopped
                elif op == "if":
                    if x[0] == "c":
                        chosen = c
                    else:
                        name, relation, bound = x[0]
                        chosen = now[name] < at(bound) if relation == "<" else now[name] == at(bound)
                    run(x[1] if chosen else x[2])
                else:
                    for now[x[0]] in range(at(x[1])):
                        run(x[2])

        try:
            run(self.body)
        except Stopped:
            return None
        return total

    def values(self):
        return [self.value(*given) for given in INPUTS]


def host(values):
    checks = "".join(f"    if (work({k}ull, {m}ull, {c}) != {value}u) return {1 + n % 100};\n"
                     for n, ((k, m, c), value) in enumerate(zip(INPUTS, values)) if value is not None)
    return f"""#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "work.h"
int main(void) {{
{checks}    return 0;
}}
"""
