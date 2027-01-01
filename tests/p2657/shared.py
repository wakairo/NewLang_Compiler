"""One of two owners that share a LifetimeDomain from outside is selected.

Each edge of an if, a match, an allocation or a loop ends one owner and hands
the other one on as it is, rebuilt, changed or initialized again. Wrong edges
and wrong uses of the result are refused. A loop can carry both owners and change their places."""
from itertools import product
from pathlib import Path
import sys
import tempfile

from edges import invoke, run

PRELUDE = """struct Page { no: u8 }
struct Bare { at: ptr<Page>, mem: Allocation }
struct Full { at: ptr<Page>, mem: Allocation, life: LifetimeDomain }
sum Side { Left, Right, }
fn main() -> unit { unit }
"""
ENTRY = """%sexport(c) fn go%d(c: bool, d: bool) -> u8 {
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
                %s
            },
        } },
    }
}
"""
FUNCTION = """fn pick%d(a: Bare, b: Bare, life: LifetimeDomain, c: bool%s) -> u8 {
    let p = a@at; let k = %s; %s
}
"""
GIVE = """fn give%d(ata: ptr<Page>, mema: Allocation, atb: ptr<Page>, memb: Allocation,
    life: LifetimeDomain, c: bool) -> Full { %s }
"""
OPEN = "let Bare { at: at%s, mem: mem%s } = %s; "
END = ("let gone%s = loan_exclusive_read(%s) { |x| destroy(at%s, x) }; "
       "deallocate(mem%s, erase_slot<Page>(gone%s)); ")
CLOSE = (OPEN % ("K", "K", "k")
         + "let no = loan_read(life) { |x| let r = ref_from_ptr(read, atK, x); read(r@no) }; "
         + END % ("K", "life", "K", "K", "K"))
DONE = OPEN % ("E", "E", "z") + END % ("E", "life", "E", "E", "E")
DOMAINS = "finalize_domain(life); finalize_domain(other); no"


def entry(number, life, selection, after, function):
    """The entry of this number, which selects itself or in a function."""
    if function:
        if "other" in selection:
            formal, actual, close = ", other: LifetimeDomain", ", other", ""
        else:
            formal, actual, close = "", "", "finalize_domain(other); "
            after = after.replace(close, "")
        return ENTRY % (FUNCTION % (number, formal, selection, after), number, life,
                        f"{close}pick{number}(a, b, life, c{actual})")
    return ENTRY % ("", number, life, f"let k = {selection}; {after}")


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


def loop(first, second, before=""):
    """A loop over both owners, three turns long, that hands these two on."""
    (x, a), (y, b) = first, second
    return (f"loop (x = a, z = b, i = u8(0)) {{ if (i >= u8(3)) {{ {DONE}break x; }} else {{ unit }}; "
            f"{before}{x}{y}continue({a}, {b}, i + u8(1)); }}")


def again(name, number, life="life"):
    """End this owner, and make one in its allocation that `life` governs."""
    return (OPEN % (name, name, name)
            + f"let old{name} = loan_exclusive_read(life) {{ |w| destroy(at{name}, w) }}; "
            f"let new{name} = loan_read({life}) {{ |s| initialize(old{name}, "
            f"Page {{ no: {number} }}, s) }}; ", f"Bare {{ at: new{name}, mem: mem{name} }}")


def give(number, way, packed=False, actual="ata, mema, atb, memb"):
    """An entry whose function takes the parts of both owners and the Domain."""
    edges = [(END % (ended, "life", ended, ended, ended),
              f"Full {{ at: at{kept}, mem: mem{kept}, life: life }}") for kept, ended in ("ab", "ba")]
    (x, a), (y, b) = edges
    body = (f"if (c) {{ {x}return {a}; }} else {{ unit }}; {y}{b}" if way == "return"
            else join(way, *edges))
    if packed:
        body = ("let a = Bare { at: ata, mem: mema }; let b = Bare { at: atb, mem: memb }; "
                f"let k = {join(way, edge('a', 'b', 'rebuild'), edge('b', 'a', 'change'))}; "
                "let Bare { at, mem } = k; Full { at: at, mem: mem, life: life }")
    call = (OPEN % ("a", "a", "a") + OPEN % ("b", "b", "b")
            + "let Full { at, mem, life: kept } = "
            f"give{number}({actual}, life, c); let k = Bare {{ at: at, mem: mem }}; ")
    return ENTRY % (GIVE % (number, body), number, "life",
                    call + (CLOSE + DOMAINS).replace("(life)", "(kept)"))


LEAVE = """fn leave%d(a: Bare, life: ref<read, LifetimeDomain>, c: bool) -> Bare {
    if (c) { %s } else { unit }; %s
}
"""


def leave(number, first, second, actual="a"):
    """An entry whose function gives its one owner back through two returns."""
    def way(how, value):
        if how == "as it is":
            return "", "a"
        text = "let Bare { at, mem } = a; "
        if how == "change":
            text += f"let w = ref_from_ptr(write, at, life); store(w@no, u8({value})); "
        return text, "Bare { at: at, mem: mem }"
    (x, a), (y, b) = way(first, 20), way(second, 30)
    call = (OPEN % ("b", "b", "b") + END % ("b", "life", "b", "b", "b")
            + f"let k = loan_read(life) {{ |x| leave{number}({actual}, x, c) }}; ")
    return ENTRY % (LEAVE % (number, f"{x}return {a};", y + b), number, "life",
                    call + CLOSE + DOMAINS)


def main():
    compiler, cc, sanitizer = sys.argv[1:4]
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    hows = {"as it is": (2, 3), "rebuild": (2, 3), "change": (20, 30), "again": (20, 30)}
    ways = ("if", "match", "allocation", "break")
    bodies, expected = {}, {}
    for number, (way, one, two) in enumerate(product(ways, hows, hows)):
        body = join(way, edge("a", "b", one), edge("b", "a", two))
        bodies[number] = body
        left, right = hows[one][0], hows[two][1]
        turns = []
        for fail in range(-1, 8):
            picked = left if fail == 2 and way == "allocation" else right
            turns += ([0] * 4 if fail == 0 else [1] * 4 if fail == 1 else
                      [picked] * 4 if way == "allocation" else [right, left] * 2)
        expected[str(number)] = " " + " ".join(map(str, turns))
    loops = (
        (3, 3, loop(("", "z"), ("", "x"))),
        (2, 2, loop(("", "x"), again("z", "u8(7)"))),
        (9, 9, loop(again("x", "u8(9)"), again("z", "u8(7)"))),
        (7, 7, loop(("", "z"), again("x", "u8(7)"))),
        (6, 5, "if (c) { %s } else { %s }" % (
            loop(again("x", "u8(5)"), ("", "z")), loop(again("z", "u8(6)"), again("x", "u8(4)")))),
    )
    for left, right, body in loops:
        number = len(bodies)
        bodies[number] = body
        expected[str(number)] = " " + " ".join(
            map(str, [left, right] * 2 + [0] * 4 + [1] * 4 + [left, right] * 12))
    sources = {number: entry(number, "life", body, CLOSE + DOMAINS, False)
               for number, body in bodies.items()}
    for number, body in bodies.items():
        sources[number + 100] = entry(number + 100, "life", body, CLOSE + DOMAINS, True)
        expected[str(number + 100)] = expected[str(number)]
    for number, way in enumerate((*ways, "return"), 200):
        sources[number] = give(number, way)
        expected[str(number)] = expected[str(4 * 4 * ways.index(way) if way in ways else 0)]
    for number, way in enumerate(ways, 210):
        sources[number] = give(number, way, True)
        expected[str(number)] = expected[str(4 * 4 * ways.index(way) + 4 + 2)]
    quiet = {"as it is": 2, "rebuild": 2, "change": None}
    for number, (one, two) in enumerate(product(quiet, quiet), 220):
        sources[number] = leave(number, one, two)
        left, right = quiet[one] or 20, quiet[two] or 30
        expected[str(number)] = " " + " ".join(
            map(str, [right, left] * 2 + [0] * 4 + [1] * 4 + [right, left] * 12))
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
        ended = OPEN % ("x", "x", "x") + END % ("x", "life", "x", "x", "x")
        first = ("let old = loan_read(life) { |x| let r = ref_from_ptr(read, p, x); "
                 "let value = read(r@no); unit }; ")
        programs = [(reason, "life", text, CLOSE + DOMAINS, code) for reason, text, code in (
            ("another Domain", loop(("", "z"), again("x", "u8(7)", "other")), "DOMAIN-MISMATCH"),
            ("one owner twice", loop(("", "z"), ("", "z")), "P3-USE-AFTER-CONSUME"),
            ("left behind", loop(("", "z"), again("z", "u8(7)")), "P3-USE-AFTER-CONSUME"),
            ("ended and handed on", loop((ended, "x"), ("", "z")), "P3-USE-AFTER-CONSUME"),
            ("pointer from before", loop(("", "z"), ("", "x"), first), "P3-STALE-POINTER"),
            ("nobody ends one", loop(("", "z"), ("", "x")).replace(DONE, ""), "P5-SCOPE-OBLIGATION"),
        )]
        programs += [(f"{way}, {reason}", life, join(way, *edges), after,
                      "DOMAIN-MISMATCH" if reason == "two Domains" else "")
                     for way, (reason, (life, edges, after)) in product(ways, wrong.items())]
        for (reason, life, text, after, code), function in product(programs, (False, True)):
            source.write_text(PRELUDE + entry(0, life, text, after, function))
            for mode in (("--check",), ("--emit-c-library", output / "wrong")):
                result = invoke(compiler, *mode, source)
                # A function with two Domains does not know which one a loop needs.
                if result.returncode != 3 or not function and code not in result.stderr:
                    raise SystemExit(f"{reason}, {function}: {result}")
        for way, packed in product(ways, (False, True)):
            source.write_text(PRELUDE + give(0, way, packed, "ata, memb, atb, mema"))
            for mode in (("--check",), ("--emit-c-library", output / "wrong")):
                result = invoke(compiler, *mode, source)
                if result.returncode != 3 or "P4-ALLOCATION-MISMATCH" not in result.stderr:
                    raise SystemExit(f"mixed parts, {way}, {packed}: {result}")
    print(f"{len(sources)} selections pass; {2 * (len(programs) + len(ways))} are refused")


if __name__ == "__main__":
    main()
