"""A loop with relations and a function that picks which allocation to hand back, one inside the other (#2476).

Such a function can hold a loop. A loop can call a function that allocates and releases, also when its body is checked
again without a refused relation. A loop around a call that picks one is refused, because a body follows one path."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
LOOPS = runpy.run_path(str(HERE / "loops.py"))
SUPPORT, ELEMENT, changed = LOOPS["SUPPORT"], LOOPS["ELEMENT"], LOOPS["changed"]
CHOICE = runpy.run_path(str(HERE.parent / "p2476" / "helper_choice.py"))

OWNERS = "(s: span<read,u8>, first: OneBacking, second: OneBacking) -> OneBacking"
SUM = ("let last = loop (p = usize(0), left = len(s), e = u8(0)) { if (left > usize(0)) { "
       "continue(p + usize(1), left - usize(1), read(element(s, p))); } else { break e; } }; ")
KEEP_FIRST, KEEP_SECOND = f"{CHOICE['SECOND']} return first;", f"{CHOICE['FIRST']} return second;"
CHOOSE = {
    "before": f"{SUM}if (last == u8(3)) {{ {KEEP_FIRST} }} else {{ {KEEP_SECOND} }}",
    "inside": f"if (len(s) == usize(3)) {{ {SUM}if (last == u8(3)) {{ unit }} else {{ unit }}; {KEEP_FIRST} }} "
              f"else {{ {KEEP_SECOND} }}",
}
FREE = f"{{ {CHOICE['FIRST']} unit }}; {CHOICE['SECOND']}"


def owners(body, picked=CHOICE["PICKED"]):
    """Two calls: the first keeps the first allocation, and the second keeps the second."""
    return (f"{CHOICE['NODE']}fn choose{OWNERS} {{ {body} }}\nfn step(s: span<read,u8>) -> unit {{\n"
            "    match try_allocate_one<Node>() { None => { unit }, Some(first) => { match try_allocate_one<Node>() {\n"
            f"        None => {{ {CHOICE['FIRST']} unit }},\n"
            f"        Some(second) => {{ let picked = choose(s, first, second); {picked} unit }}, }} }}, }}\n}}\n"
            "fn main() -> unit { let a = Array<u8,3>{u8(1), u8(7), u8(3)}; loan_read(a) { |x| step(array_span(x)) }; "
            "loan_read(a) { |x| step(subspan(array_span(x), usize(0), usize(1))) }; unit }\n")


def around(step):
    """A loop calls `step(u8)` once for each element, after its first relation was refused."""
    node = "struct Node { payload: u8, }\n"
    return (f"{node}{step}fn over(s: span<read,u8>, n: usize) -> usize {{ if (n <= len(s)) {{\n"
            "    loop (p = usize(0), left = n) { if (left > usize(0)) { step(read(element(s, p)));\n"
            "        continue(p + usize(1), left - usize(1)); } else { break p; } }\n} else { usize(99) } }\n"
            "fn main() -> unit { let a = Array<u8,3>{u8(1), u8(7), u8(3)}; "
            "let k = loan_read(a) { |x| over(array_span(x), usize(2)) }; assert(k == usize(2)); unit }\n")


def step(some):
    return ("fn step(v: u8) -> unit {\n    match try_allocate_one<Node>() { None => { unit }, Some(first) => {\n"
            f"        match try_allocate_one<Node>() {{ None => {{ {CHOICE['FIRST']} unit }}, Some(second) => {{ {some} unit }}, }} }}, }}\n}}\n")


def traced(cc, sanitizer, root, name, code, keeps):
    """`keeps` says for each round whether the first allocation is the one that is released last."""
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                                            "-fno-omit-frame-pointer", "-fno-pie"]
    exe = CHOICE["build"](cc, root, code, [*CHOICE["STRICT"], "-O2", *flags],
                          [HERE.parent / "p2429/trace.c", *CHOICE["STRICT"]], name)
    for fail in range(2 * len(keeps) + 1):
        got = CHOICE["run"]([exe], P2429_FAIL=str(fail), P2429_LATER="0")
        want = CHOICE["expected"](keeps, fail)
        assert (got.returncode, got.stdout.split(), got.stderr) == (0, want, ""), (name, fail, got, want)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2506-choices-") as temporary:
        directory = Path(temporary)

        def write(name, text):
            path = directory / f"{name}.nl"
            path.write_text(text)
            return path

        def refused(name, text, code):
            path = write(name, text)
            outputs = directory / name
            outputs.mkdir()
            SUPPORT["reject"](compiler, path, outputs, code)

        for name, body in CHOOSE.items():
            text = owners(body)
            traced(host, sanitizer, directory, name, SUPPORT["success"](compiler, write(name, text)).decode(), (True, False))
            refused(name + "-leak", owners(body, ""), "P5-SCOPE-OBLIGATION")
            refused(name + "-twice", owners(body, CHOICE["PICKED"] + CHOICE["again"]("picked")), "P3-USE-AFTER-CONSUME")
            refused(name + "-other", owners(changed(body, KEEP_FIRST, f"{CHOICE['FIRST']} return first;")), "P3-USE-AFTER-CONSUME")
            refused(name + "-element", owners(changed(body, "p = usize(0)", "p = usize(1)")), "P8-SIGNATURE-PRECISION")
        traced(host, sanitizer, directory, "around", SUPPORT["success"](compiler, write("around", around(step(FREE)))).decode(),
               (False, False))
        refused("around-leak", around(step(CHOICE["FIRST"])), "P5-SCOPE-OBLIGATION")
        refused("around-twice", around(step(CHOICE["FIRST"] + CHOICE["again"]("first"))), "P3-USE-AFTER-CONSUME")
        refused("around-element", changed(around(step(FREE)), "left = n", "left = len(s)").replace("p = usize(0)", "p = usize(1)"), ELEMENT)
        # The body of a loop follows no path of its own, so the check that opens `choose` there refuses this. The summary
        # of `choose` does not need the path.
        choose = CHOICE["BOTH"] + step("let picked = choose(v == u8(7), first, second); " + CHOICE["PICKED"])
        traced(host, sanitizer, directory, "around-choice",
               SUPPORT["success"](compiler, write("around-choice", around(choose))).decode(), (False, True))
        refused("around-choice-other", around(choose.replace("return second;", "return first;")), "P3-USE-AFTER-CONSUME")


if __name__ == "__main__":
    main(*sys.argv[1:4])
