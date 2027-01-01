"""What is known of places after a way through the program exchanged their contents (#2670).

usage: rotate.py NEWLANGC CC SANITIZER

Each turn moves the contents of N places by one, and the content of the last place to the first one. In a loop
every content gets there, after up to N turns, and no answer depends on N.
"""
import itertools
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402

newlangc, cc, sanitizer = sys.argv[1:]
LENGTHS = (2, 3, 8)

TYPES = """struct Pair { a: u8, b: u8 }
struct Claim { data: HeapArray<u8>, tag: u8 }
fn swap_claims(a: ref<write,Claim>, b: ref<write,Claim>, spare: HeapArray<u8>) -> HeapArray<u8> {
    let x = replace(a@data, spare); let y = replace(b@data, x); replace(a@data, y) }
"""
THIRD = "let s = array_span({}); read(element(s, usize(3)))"


def allocated(step):
    return f"match try_heap_array<u8>(usize(1)) {{ None => {{ unit }}, Some(spare) => {{\n        {step} }}, }}"


class Arrays:
    place, type = "w", "HeapArray<u8>"
    bad, good, other = 1, 4, 8  # the lengths of the arrays

    def make(self, i):
        return f"x{i}"

    def turn(self, n, lent):
        """Puts a spare into place 0, what that had into place 1, and so on, and gives the last content to place 0."""
        def put(i, what):
            return (f"replace(c{i}{self.place[1:]}, {what})" if lent else
                    f"loan_write(c{i}) {{ |w| replace({self.place}, {what}) }}")
        lines = [f"let t0 = {put(0, 'spare')};"] + [f"let t{i} = {put(i, f't{i - 1}')};" for i in range(1, n)]
        return allocated("\n        ".join(lines + [f"let out = {put(0, f't{n - 1}')}; release_heap(out)"]))

    def use(self):
        return f"loan_read(c0) {{ |w| {THIRD.format(self.place)} }}"

    def end(self, i):
        return f"release_heap(c{i});"


class Products(Arrays):
    place, type = "w@data", "Claim"

    def make(self, i):
        return f"Claim {{ data: x{i}, tag: u8(1) }}"

    def end(self, i):
        return f"let Claim {{ data: d{i}, tag: q{i} }} = c{i}; release_heap(d{i});"


class SameNumber:
    """All lengths are one number that only the run knows."""
    good = other = "k"

    def use(self):
        return f"if (usize(3) < k) {{ {super().use()} }} else {{ u8(0) }}"


class SameArrays(SameNumber, Arrays):
    pass


class SameProducts(SameNumber, Products):
    pass


class ThroughRefs(Products):
    """A function exchanges two at a time, from the last pair on."""

    def turn(self, n, lent):
        out, spare = "", "spare"
        for i in range(n - 1, 0, -1):
            swap = f"swap_claims(a, b, {spare})"
            out += (f"let s{i} = swap_claims(c{i - 1}, c{i}, {spare});" if lent else
                    f"let s{i} = loan_write(c{i - 1}) {{ |a| loan_write(c{i}) {{ |b| {swap} }} }};") + "\n        "
            spare = f"s{i}"
        return allocated(out + f"release_heap({spare})")


class Numbers(Arrays):
    """The place holds an index into an array of four."""
    type = "usize"
    bad, good, other = 4, 3, 3

    def turn(self, n, lent):
        return "{ let spare = usize(0); " + re.search("let t0.*out = [^;]*;", super().turn(n, lent), re.S)[0] + " unit }"

    def use(self):
        return ("{ let z = Array<u8,4> { u8(1), u8(2), u8(3), u8(4) }; "
                "loan_read(z) { |w| read(element(array_span(w), c0)) } }")

    def end(self, i):
        return ""


KINDS = {"arrays": Arrays(), "products": Products(), "same arrays": SameArrays(),
         "same products": SameProducts(), "refs": ThroughRefs(), "numbers": Numbers()}
LOOP = "loop ({0} = usize(0)) {{ if ({0} < {1}) {{ {2}; continue({0} + usize(1)); }} else {{ break unit; }} }}"
WAYS = {
    "if": lambda turn: f"if (k < usize(9)) {{ {turn} }} else {{ unit }}",
    "match": lambda turn: f"match if (k < usize(9)) {{ Option<u8>::Some(u8(1)) }} else {{ Option<u8>::None }} "
                          f"{{ None => {{ unit }}, Some(z) => {{ {turn} }}, }}",
    "loop": lambda turn: LOOP.format("i", "k", turn),
    "nested loops": lambda turn: LOOP.format("i", "k", LOOP.format("j", "usize(2)", turn)),
}


def program(kind, way, n, sizes, function, element):
    numbers = kind is KINDS["numbers"]
    work = WAYS[way](kind.turn(n, function))
    text = TYPES
    if function:
        text += f"fn work(k: usize, {', '.join(f'c{i}: ref<write,{kind.type} >' for i in range(n))}) -> unit {{ {work} }}\n"
        work = f"work(k, {', '.join(f'r{i}' for i in range(n))})"
        for i in range(n):
            work = f"loan_write(c{i}) {{ |r{i}| {work} }}"
    body = ("".join(f"let c{i} = {kind.make(i)}; " for i in range(n)) + f"\n    {work};\n    let seen = {kind.use()};\n    "
            + " ".join(kind.end(i) for i in range(n)) + " seen")
    for i in reversed(range(n)):
        size = sizes[i] if sizes[i] == "k" else f"usize({sizes[i]})"
        if numbers:
            body = f"let x{i} = {size}; " + body
            continue
        undo = " ".join(f"release_heap(x{j});" for j in range(i))
        body = (f"match try_heap_array<u8>({size}) {{ None => {{ {undo} u8(0) }}, "
                f"Some(x{i}) => {{ {body} }}, }}")
    text += f"export(c) fn go(k: usize) -> u8 {{ {body} }}\nfn main() -> unit {{ unit }}\n"
    return (text.replace("heap_array<u8>", "heap_array<Pair>").replace("HeapArray<u8>", "HeapArray<Pair>")
            .replace("read(element(s, usize(3)))", "let e = element(s, usize(3)); read(e@b)") if element == "Pair" else text)


def run(*command):
    return subprocess.run(list(map(str, command)), capture_output=True, text=True)


def forms():
    """The kind, the way, the places, whether a function does it, the place whose content is refused, and the element."""
    for name, way, n in itertools.product(KINDS, WAYS, LENGTHS):
        if n == 8 and name.startswith("same"):
            continue
        # One turn brings only the last content to the first place.
        last = (1, n - 1) if "loop" in way and n > 2 else (n - 1,)
        for at in (-1, *last):
            yield name, way, n, False, at, "u8"
            # A function cannot name a ref of a bare heap array, and does not know whether several lengths are equal.
            if n == 3 and name in ("products", "refs", "numbers"):
                yield name, way, n, True, at, "u8"
            if n == 3 and name in ("arrays", "products", "refs"):
                yield name, way, n, False, at, "Pair"


def main(work):
    wrong, count, runs = [], 0, TYPES + "fn main() -> unit { unit }\n"
    source, calls = work / "source.nl", []
    for where in part(forms()):
        name, way, n, function, at, element = where
        kind = KINDS[name]
        sizes = [kind.other] * n
        sizes[at] = kind.good if at < 0 else kind.bad
        text = program(kind, way, n, sizes, function, element)
        source.write_text(text)
        results = [run(newlangc, "--check", source)]
        if at >= 0:
            results.append(run(newlangc, "--emit-c-library", work / "library", source))
        elif element == "u8" and n == 3:
            calls.append(f"go{count}")
            runs += text.removeprefix(TYPES).replace("fn main() -> unit { unit }\n", "").replace(
                "fn go(", f"fn go{count}(").replace("work(", f"work{count}(")
        count += 1
        if any(r.returncode != (3 if at >= 0 else 0) or at >= 0 and "SPAN-ELEMENT-BOUNDS]" not in r.stderr for r in results):
            wrong.append((where, [(r.returncode, r.stderr[:200]) for r in results]))
    for line in wrong:
        print(line)
    assert not wrong, f"{len(wrong)} of {count}"
    # All the accepted ones run in one program.
    source.write_text(runs)
    made = run(newlangc, "--emit-c-library", work / "library", source)
    assert made.returncode == 0, made.stderr
    (work / "driver.c").write_text(
        '#include "library.h"\nint main(void) { unsigned sum = 0; for (size_t k = 0; k < 20; ++k) sum += '
        + " + ".join(f"{call}(k)" for call in calls) + "; return sum > 1000000; }\n")
    flags = ["-std=c17", "-O0", "-w"] + ([] if sanitizer == "none" else [f"-fsanitize={sanitizer}"])
    built = run(cc, *flags, work / "library.c", work / "driver.c", "-o", work / "program")
    assert built.returncode == 0, built.stderr
    ran = run(work / "program")
    assert ran.returncode == 0, ran.stderr
    print(f"p2670: {count} programs that exchange what their places hold, and {len(calls)} of them run")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        main(Path(directory))
