"""One of two owners that share a LifetimeDomain from outside is selected.

Each edge of an if, a match, an allocation or a loop ends one owner and hands
the other one on as it is, rebuilt, changed or initialized again. Wrong edges
and wrong uses of the result are refused."""
from itertools import product
from pathlib import Path
import sys
import tempfile

from edges import invoke, run

PRELUDE = """struct Page { no: u8 }
struct Bare { at: ptr<Page>, mem: Allocation }
sum Side { Left, Right, }
fn main() -> unit { unit }
"""
ENTRY = """export(c) fn go%d(c: bool, d: bool) -> u8 {
    match try_allocate_one<Page>() {
        None => { u8(0) },
        Some(one) => { match try_allocate_one<Page>() {
            None => { let OneBacking { allocation, raw } = one; deallocate(allocation, raw); u8(1) },
            Some(two) => {
                let life = lifetime_domain(); let other = lifetime_domain();
                let OneBacking { allocation: m, raw: r } = one; let s = into_slot<Page>(r);
                let p = loan_read(life) { |x| initialize(s, Page { no: u8(2) }, x) };
                let OneBacking { allocation: n, raw: t } = two; let u = into_slot<Page>(t);
                let q = loan_read(%s) { |x| initialize(u, Page { no: u8(3) }, x) };
                let a = Bare { at: p, mem: m }; let b = Bare { at: q, mem: n };
                let k = %s;
                %s
            },
        } },
    }
}
"""
OPEN = "let Bare { at: at%s, mem: mem%s } = %s; "
END = ("let gone%s = loan_exclusive_read(%s) { |x| destroy(at%s, x) }; "
       "deallocate(mem%s, erase_slot<Page>(gone%s)); ")
CLOSE = (OPEN % ("K", "K", "k")
         + "let no = loan_read(life) { |x| let r = ref_from_ptr(read, atK, x); read(r@no) }; "
         + END % ("K", "life", "K", "K", "K"))
DOMAINS = "finalize_domain(life); finalize_domain(other); no"


def edge(kept, ended, how, life="life", ends=True):
    """What one edge does, and the owner that it hands on."""
    number = {"a": 20, "b": 30}[kept]
    text = OPEN % (ended, ended, ended) + END % (ended, life, ended, ended, ended) if ends else ""
    if how == "as it is":
        return text, kept
    text += OPEN % (kept, kept, kept)
    if how == "change":
        text += (f"loan_read(life) {{ |x| let w = ref_from_ptr(write, at{kept}, x); "
                 f"store(w@no, u8({number})) }}; ")
    if how == "again":
        text += (f"let old{kept} = loan_exclusive_read(life) {{ |x| destroy(at{kept}, x) }}; "
                 f"let at{kept}2 = loan_read(life) {{ |x| initialize(old{kept}, "
                 f"Page {{ no: u8({number}) }}, x) }}; ")
        return text, f"Bare {{ at: at{kept}2, mem: mem{kept} }}"
    return text, f"Bare {{ at: at{kept}, mem: mem{kept} }}"


def join(way, first, second):
    (x, a), (y, b) = first, second
    if way == "if":
        return f"if (c) {{ {x}{a} }} else {{ {y}{b} }}"
    if way == "match":
        return (f"match if (c) {{ Side::Left }} else {{ Side::Right }} "
                f"{{ Left => {{ {x}{a} }}, Right => {{ {y}{b} }}, }}")
    if way == "allocation":
        return (f"match try_allocate_one<u8>() {{ None => {{ {x}{a} }}, Some(g) => {{ "
                f"let OneBacking {{ allocation, raw }} = g; deallocate(allocation, raw); {y}{b} }}, }}")
    return (f"loop (i = u8(0)) {{ if (i < u8(2)) {{ continue(i + u8(1)); }} else {{ unit }}; "
            f"if (c) {{ {x}break {a}; }} else {{ {y}break {b}; }} }}")


def main():
    compiler, cc, sanitizer = sys.argv[1:4]
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    hows = {"as it is": (2, 3), "rebuild": (2, 3), "change": (20, 30), "again": (20, 30)}
    ways = ("if", "match", "allocation", "break")
    sources, expected = {}, {}
    for number, (way, one, two) in enumerate(product(ways, hows, hows)):
        body = join(way, edge("a", "b", one), edge("b", "a", two))
        sources[number] = ENTRY % (number, "life", body, CLOSE + DOMAINS)
        left, right = hows[one][0], hows[two][1]
        turns = []
        for fail in range(-1, 8):
            picked = left if fail == 2 and way == "allocation" else right
            turns += ([0] * 4 if fail == 0 else [1] * 4 if fail == 1 else
                      [picked] * 4 if way == "allocation" else [right, left] * 2)
        expected[str(number)] = " " + " ".join(map(str, turns))
    kept = edge("a", "b", "as it is"), edge("b", "a", "as it is")
    wrong = {
        "two Domains": ("other", (edge("a", "b", "as it is", "other"), kept[1]), CLOSE + DOMAINS),
        "left": ("life", (edge("a", "b", "as it is", ends=False), kept[1]), CLOSE + DOMAINS),
        "Domain first": ("life", kept, "finalize_domain(life); " + CLOSE + "finalize_domain(other); no"),
        "used twice": ("life", kept, CLOSE + CLOSE.replace("K", "L").replace("no =", "on =") + DOMAINS),
        "older pointer": ("life", kept, CLOSE.replace("atK, x); read", "p, x); read") + DOMAINS),
        "not ended": ("life", kept, "let no = u8(0); " + DOMAINS),
    }
    with tempfile.TemporaryDirectory() as name:
        output = Path(name)
        numbers = run(compiler, cc, flags, output, PRELUDE, sources)
        if numbers != expected:
            raise SystemExit("\n".join(f"{key}: {numbers.get(key)} {value}"
                                       for key, value in expected.items() if numbers.get(key) != value))
        source = output / "wrong.nl"
        for way, (reason, (life, edges, after)) in product(ways, wrong.items()):
            source.write_text(PRELUDE + ENTRY % (0, life, join(way, *edges), after))
            for mode in (("--check",), ("--emit-c-library", output / "wrong")):
                result = invoke(compiler, *mode, source)
                if result.returncode != 3 or (
                        reason == "two Domains" and "DOMAIN-MISMATCH" not in result.stderr):
                    raise SystemExit(f"{way}, {reason}: {result}")
    print(f"{len(sources)} selections pass; {len(ways) * len(wrong)} are refused")


if __name__ == "__main__":
    main()
