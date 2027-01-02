"""A function can choose between two allocations and release both before it returns (#2476).

The entry calls such a function, which used to stop CHECK with an internal error. Every program runs with each request
failing in turn, and its requests and releases are compared with a trace that is stated from the source. Each kind of
broken release is refused for its own reason. The number of paths does not grow with the number of calls."""

from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from heap_trace import HERE, STRICT, build, run

NODE = "struct Node { next: Option<ptr<Node>>, payload: u8, }\n"
PARAMETERS = "(keep: bool, first: OneBacking, second: OneBacking) -> OneBacking"


def release(name):
    return f"let OneBacking {{ allocation, raw }} = {name}; deallocate(allocation, raw);"


def again(name):
    return f" {{ {release(name)} unit }}; "


FIRST, SECOND, PICKED = release("first"), release("second"), release("picked")
BOTH = f"fn choose{PARAMETERS} {{ if (keep) {{ {SECOND} return first; }} else {{ {FIRST} return second; }} }}\n"
CALL = "let picked = choose(keep, first, second);"
# Functions, and how `step` obtains the kept allocation. A true `keep` always keeps the first.
CHOICES = {
    "returns": (BOTH, CALL),
    "early return": (f"fn choose{PARAMETERS} {{ if (keep) {{ {SECOND} return first; }} else {{ unit }}; {FIRST} second }}\n", CALL),
    "late return": (f"fn choose{PARAMETERS} {{ let kept = if (keep) {{ {SECOND} first }} else {{ {FIRST} return second; }};"
                    " kept }\n", CALL),
    "forwarded": (BOTH + f"fn outer{PARAMETERS} {{ choose(keep, first, second) }}\n",
                  "let picked = outer(keep, first, second);"),
    "value": ("", f"let picked = if (keep) {{ {SECOND} first }} else {{ {FIRST} second }};"),
    "renamed": ("", f"let kept = if (keep) {{ {SECOND} first }} else {{ {FIRST} second }}; let picked = kept;"),
}
TAKERS = f"""fn drop(x: OneBacking) -> unit {{ {release("x")} unit }}
fn drop_first(x: OneBacking, n: usize) -> unit {{ {release("x")} unit }}
fn drop_second(n: usize, x: OneBacking) -> unit {{ {release("x")} unit }}
fn same(x: OneBacking) -> OneBacking {{ x }}
fn number(x: OneBacking) -> usize {{ {release("x")} usize(3) }}
fn perhaps(x: OneBacking) -> Option<usize> {{ {release("x")} Option<usize>::Some(usize(3)) }}
struct Pair {{ a: usize, b: usize }}
"""
DIRECT, EITHER = "choose(keep, first, second)", "if (keep) { usize(1) } else { usize(2) }"
# The call stands inside another expression, which goes on with the state that the call leaves.
PLACES = {
    "argument": f"drop({DIRECT});",
    "first argument": f"drop_first({DIRECT}, {EITHER});",
    "second argument": f"drop_second({EITHER}, {DIRECT});",
    "nested": f"drop(same({DIRECT}));",
    "nested twice": f"drop_second(usize(1), same(same({DIRECT})));",
    "initializer": f"let pair = Pair {{ a: number({DIRECT}), b: {EITHER} }};",
    "last initializer": f"let pair = Pair {{ a: {EITHER}, b: number({DIRECT}) }};",
    "match": f"match perhaps({DIRECT}) {{ None => {{ unit }}, Some(n) => {{ unit }}, }};",
    "condition": f"if (number({DIRECT}) < usize(4)) {{ unit }} else {{ unit }};",
    "operand": f"let sum = usize(1) + number({DIRECT});",
    "returned": "drop(outer(keep, first, second));",
    "returned nested": "drop(inner(keep, first, second));",
}
OUTER = f"fn outer{PARAMETERS} {{ return {DIRECT}; }}\nfn inner{PARAMETERS} {{ return same({DIRECT}); }}\n"


def program(choice, keep=(True,), end=PICKED, change=None):
    if choice in PLACES:
        functions, picked = BOTH + TAKERS + (OUTER if "returned" in choice else ""), PLACES[choice]
        end = end.removeprefix(PICKED)
    else:
        functions, picked = CHOICES[choice]
    step = f"""fn step(keep: bool) -> unit {{
    match try_allocate_one<Node>() {{
        None => {{ unit }},
        Some(first) => {{ match try_allocate_one<Node>() {{
            None => {{ {FIRST} unit }},
            Some(second) => {{ {picked} {end} unit }},
        }} }},
    }}
}}
"""
    text = NODE + functions + step
    if change:
        text = change(text)
    calls = " ".join(f"step({str(value).lower()});" for value in keep)
    return text + f"fn main() -> unit {{ {calls} unit }}\n"


def expected(keep, fail):
    """The requests and releases in order: the other allocation goes first, then the kept one."""
    events, request = [], 0
    for value in keep:
        held = []
        for _ in range(2):
            request += 1
            if request == fail:
                events += [f"N{request}", *(f"F{one}" for one in held)]
                break
            events.append(f"A{request}")
            held.append(request)
        else:
            events += [f"F{one}" for one in (reversed(held) if value else held)]
    return events


def replaced(old, new):
    def change(text):
        assert text.count(old) >= 1, (old, text)
        return text.replace(old, new, 1)
    return change


BROKEN = {
    "leak": (dict(end=""), {"P5-SCOPE-OBLIGATION"}),
    "leak in one arm": (dict(change=replaced("{ " + SECOND, "{ ")), {"P5-SCOPE-OBLIGATION", "P6-AVAILABILITY-JOIN"}),
    "released twice": (dict(end=PICKED + again("picked")), {"P3-USE-AFTER-CONSUME"}),
    "released twice in one arm": (dict(change=replaced("{ " + SECOND, "{ " + SECOND + again("second"))), {"P3-USE-AFTER-CONSUME"}),
    "first again": (dict(end=PICKED + again("first")), {"P3-USE-AFTER-CONSUME"}),
    "second again": (dict(end=PICKED + again("second")), {"P3-USE-AFTER-CONSUME"}),
    "raw of the other": (dict(change=replaced("{ " + SECOND, "{ let OneBacking { allocation: a, raw: other } = first; "
                                              + SECOND.replace("raw);", "other);"))),
                         {"P4-ALLOCATION-MISMATCH", "P3-USE-AFTER-CONSUME"}),  # `first` is also kept after it was taken apart
    "released and kept": (dict(change=replaced("{ " + SECOND, "{ " + FIRST)), {"P3-USE-AFTER-CONSUME"}),
}


def main():
    compiler, cc, sanitizer = sys.argv[1:]
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                                            "-fno-omit-frame-pointer", "-fno-pie"]
    native = refused = 0
    with TemporaryDirectory(prefix="helper-choice-") as temp:
        root = Path(temp)
        path = root / "program.nl"

        def compiled(text, *options):
            path.write_text(text)
            return subprocess.run([compiler, *options, str(path)], capture_output=True, text=True)

        for number, choice in enumerate([*CHOICES, *PLACES]):
            for keep in ((True,), (False,), (True, False)):
                result = compiled(program(choice, keep))
                assert result.returncode == 0 and not result.stderr, (choice, keep, result)
                exe = build(cc, root, result.stdout, [*STRICT, "-O2", *flags],
                            [HERE.parent / "p2429/trace.c", *STRICT], f"n{number}-{len(keep)}{keep[0]}")
                for fail in range(2 * len(keep) + 1):
                    got = run([exe], P2429_FAIL=str(fail), P2429_LATER="0")
                    want = expected(keep, fail)
                    assert (got.returncode, got.stdout.split(), got.stderr) == (0, want, ""), (choice, keep, fail, got, want)
                    native += 1
            # A node without links has no second reading that could accept the program instead.
            plain = compiled(program(choice, (True, False)).replace(NODE, "struct Node { payload: u8, }\n"))
            assert plain.returncode == 0 and not plain.stderr, (choice, plain)
            exe = build(cc, root, plain.stdout, [*STRICT, "-O2", *flags],
                        [HERE.parent / "p2429/trace.c", *STRICT], f"p{number}")
            got = run([exe], P2429_FAIL="0", P2429_LATER="0")
            assert (got.returncode, got.stdout.split()) == (0, expected((True, False), 0)), (choice, got)
            native += 1
            for name, (parts, codes) in BROKEN.items():
                if choice in PLACES and name in ("leak", "released twice", "raw of the other"):
                    continue  # the kept allocation has no name here, or another reason comes first
                for options in (["--check"], []):
                    result = compiled(program(choice, **parts), *options)
                    code = re.findall(r"\[([A-Z][A-Z0-9-]+)\]", result.stderr)
                    assert result.returncode == 3 and not result.stdout and code[0] in codes, (choice, name, result)
                refused += 1
        for text, code in ((f"same({DIRECT});", "P5-DISCARDABLE-REQUIRED"), (f"let kept = same({DIRECT});", "P5-SCOPE-OBLIGATION")):
            leak = compiled(program("argument").replace(PLACES["argument"], text), "--check")
            assert leak.returncode == 3 and code in leak.stderr, (text, leak)
            refused += 1
        # Paths would double with each call. Sixteen of them are the most that one body is checked along.
        many = compiled(program("returns", (True, False) * 32))
        assert many.returncode == 0 and not many.stderr, many
        # One body that chooses again would need them, so it stays refused. It never ends in an internal error.
        once = program("returns")
        body = once[once.index("    match"):once.index("\n}\nfn main")]
        result = compiled(once.replace(body, body + ";\n" + body), "--check")
        assert result.returncode == 3 and "CONTROL-PATH-LIMIT" in result.stderr, result
    assert (native, refused) == (216, 110), (native, refused)
    print(f"helper choices: {native} native runs, {refused} broken programs refused")


if __name__ == "__main__":
    main()
