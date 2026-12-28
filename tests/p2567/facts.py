"""The decision of the linear facts does not depend on how many there are, and what nothing enters needs no proof (#2567).

usage: facts.py NEWLANGC HOST SANITIZER

A right program has a wrong one beside it that differs in one place. The programs run at the ends of their types."""
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
SIGNED = {"i8": 7, "i32": 31, "i64": 63}
UNSIGNED = {"u8": 8, "u32": 32, "u64": 64, "usize": 64}


def program(kind, names, body, calls):
    """f with the given body, and calls of it that have to give the results."""
    lines = []
    for n, (values, result) in enumerate(calls):
        for i, value in enumerate((*values, result)):
            if value < 0:
                lines.append(f"let z{n}_{i} = {kind}(0) - {kind}({-value - 1}); let v{n}_{i} = z{n}_{i} - {kind}(1);")
            else:
                lines.append(f"let v{n}_{i} = {kind}({value});")
        actual = ", ".join(f"v{n}_{i}" for i in range(len(values)))
        lines.append(f"let r{n} = f({actual}); assert(r{n} == v{n}_{len(values)});")
    names = ", ".join(f"{name}: {kind}" for name in names)
    return f"fn f({names}) -> {kind} {{ {body} }}\nfn main() -> unit {{ {' '.join(lines)} unit }}\n"


def cases():
    """name: right program, and the wrong ones as (label, old text, new text)."""
    out = {}
    for kind, bits in SIGNED.items():
        most, least, zero = (1 << bits) - 1, -(1 << bits), f"{kind}(0)"
        # The type holds a difference of two values that are not negative, and one of two whose order is known.
        out[f"difference-{kind}"] = (
            program(kind, "ab", f"if ({zero} <= a && {zero} <= b) {{ a - b }} else {{ {zero} }}",
                    [((most, 0), most), ((0, most), -most), ((least, most), 0)]),
            [("a", f"{zero} <= a && ", ""), ("b", f" && {zero} <= b", "")])
        out[f"sum-{kind}"] = (
            program(kind, "abc", f"if ({zero} <= b && {zero} <= c && b <= c && a <= {zero}) {{ let d = a + c; d - b }} "
                    f"else {{ {zero} }}", [((least, 0, most), -1), ((least, most, most), least), ((0, 0, most), most)]),
            [("order", " && b <= c", ""), ("sign", f" && a <= {zero}", "")])
        # A quotient bounds a product if neither its dividend nor the compared factor is negative. The divisor can be.
        out[f"quotient-{kind}"] = (
            program(kind, "axy", f"if ({zero} <= x && {zero} <= a && y != {zero}) {{ let q = a / y; "
                    f"if (x <= q) {{ let p = x * y; a - p }} else {{ {zero} }} }} else {{ {zero} }}",
                    [((most, most, 1), 0), ((most, 1, most), 0), ((most, 0, -1), 0), ((5, 0, least), 5),
                     ((-1, 0, 2), 0), ((0, least, 1), 0), ((5, 1, -1), 0), ((least, 0, -1), 0)]),
            [("dividend", f" && {zero} <= a", ""), ("factor", f"{zero} <= x && ", ""),
             ("compared", "x <= q", "q <= x"), ("divided", "a / y", "a / x"), ("nonzero", f" && y != {zero}", "")])
        out[f"limit-{kind}"] = (
            program(kind, "xy", f"if (x < {zero}) {{ return {zero}; }} else {{ unit }}; "
                    f"if ({zero} < y) {{ let q = {kind}({most}) / y; if (x > q) {{ return {zero}; }} else {{ unit }}; unit }} "
                    f"else {{ return {zero}; }}; x * y",
                    [((most, 1), most), ((1, most), most), ((2, most), 0), ((least, 1), 0), ((1, -1), 0)]),
            [("factor", f"if (x < {zero})", f"if (y < {zero})"), ("compared", "x > q", "x < q"),
             ("smaller", "x * y", f"let z = y + {kind}(1); x * z")])
    for kind, bits in UNSIGNED.items():
        most, zero = (1 << bits) - 1, f"{kind}(0)"
        # A row before the last one and its side.
        out[f"row-{kind}"] = (
            program(kind, ("row", "column", "side"),
                    f"if (side <= {kind}(15) && row < side && column < side) {{ let start = row * side; start + column }} "
                    f"else {{ {zero} }}", [((14, 14, 15), 224), ((0, 0, 1), 0), ((most, most, most), 0)]),
            [("row", " && row < side", ""), ("side", f"side <= {kind}(15) && ", "")])
        # What a division keeps.
        out[f"quotient-{kind}"] = (
            program(kind, "axy", f"if ({zero} < y) {{ let q = a / y; if (x <= q) {{ let p = x * y; a - p }} "
                    f"else {{ {zero} }} }} else {{ {zero} }}",
                    [((most, most, 1), 0), ((most, 1, most), 0), ((most, 0, 1), most), ((most, most, most), 0)]),
            [("compared", "x <= q", "q <= x"), ("divided", "a / y", "a / x"), ("more", "a - p", "p - a")])
    # A proof from more comparisons, and with more values, than a search for a short one combines.
    for length in (9, 20):
        names = [f"a{i}" for i in range(length + 1)]
        known = " ".join(f"assert({a} <= {b});" for a, b in zip(names, names[1:]))
        out[f"order-{length}"] = (
            program("usize", names, f"{known} a{length} - a0", [(tuple(range(length + 1)), length)]),
            [(f"without-{i}", f"assert(a{i} <= a{i + 1});", "") for i in (0, length // 2, length - 1)])
        names = names[:-1]
        small = " ".join(f"assert({name} < usize(9));" for name in names)
        sums = " ".join(f"let t{i} = {f't{i - 1}' if i > 1 else 'a0'} + a{i};" for i in range(1, length))
        out[f"sum-of-{length}"] = (
            program("usize", (*names, "b"), f"{small} {sums} assert(t{length - 1} <= b); b - a0",
                    [((*[8] * length, 8 * length), 8 * length - 8)]),
            [("bound", f"assert(t{length - 1} <= b);", ""), ("other", f"assert(t{length - 1} <= b);", f"assert(b <= t{length - 1});")])
    return out


# What nothing enters: the text, the noted condition with the answer that it never has, and changes after which
# something does enter. The note is there only if the proof needed it.
NEVER = {
    "arm": ("fn f(x: u8) -> u8 { assert(x < u8(7)); if (x < u8(9)) { u8(0) } else { x + u8(250) } }",
            "x < u8(9)", "false", [("x < u8(7)", "x < u8(10)")]),
    "joined": ("fn f(x: usize, y: usize) -> usize { if (x < y && y < x) { x - usize(9) } else { usize(0) } }",
               "x < y && y < x", "true", [("y < x", "y <= y")]),
    "nested": ("fn f(x: usize, y: usize, z: usize) -> usize { if (x < y) { if (y < z) { if (z < x) { z - usize(9) } "
               "else { usize(0) } } else { usize(0) } } else { usize(0) } }",
               "z < x", "true", [("x < y", "x < usize(9)"), ("y < z", "y < usize(9)")]),
    "loop": ("fn f(n: u8) -> u8 { loop (i = u8(3)) { if (i < u8(3)) { continue(i + u8(255)); } else { break i; } } }",
             "i < u8(3)", "true", [("i = u8(3)", "i = n")]),
}
QUIET = {
    "proved": "fn f(x: u8) -> u8 { assert(x < u8(5)); if (x < u8(9)) { u8(0) } else { x + u8(1) } }",
    "empty": "fn f(x: u8) -> u8 { assert(x < u8(5)); if (x < u8(9)) { u8(0) } else { u8(1) } }",
    # Nothing gets behind the loop, but the condition around it can be true.
    "endless": "fn f(n: usize) -> usize { if (usize(3) <= n) { let k = loop (i = usize(0)) { if (n == i) { "
               "return usize(0); } else { unit }; if (i == usize(1)) { break i; } else { unit }; continue(i); }; "
               "k - usize(9) } else { usize(0) } }",
}


def place(text, condition):
    line = text[:text.index(condition)].count("\n") + 1
    column = text.index(condition) - text.rfind("\n", 0, text.index(condition))
    return f"{line}:{column}-{line}:{column + len(condition)}"


def main(compiler, host, sanitizer):
    run = SUPPORT["run"]
    with TemporaryDirectory(prefix="p2567-") as temporary:
        work = Path(temporary)

        def write(name, text):
            path, directory = work / f"{name}.nl", work / name
            path.write_text(text)
            directory.mkdir()
            return path, directory

        def noted(path, directory, where, answer):
            """Accepted with one note, and the C runs. The note changes neither the verdict nor the C."""
            note = f":{where}: note[UNENTERED-ARM]: this is never {answer} here"
            outputs = []
            for mode in (("--check",), (), ("--emit-c17-to", directory / "made.c")):
                done = run(compiler, *mode, path)
                message = done.stderr.decode()
                assert done.returncode == 0, (path, done)
                assert note in message and message.count("note[") == 1 and "error" not in message, (path, message)
                outputs.append(done.stdout)
            made = directory / "made.c"
            assert not outputs[0] and outputs[1] == made.read_bytes() and not outputs[2], path
            flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-no-pie"]
            for optimization in ("-O0", "-O2"):
                SUPPORT["success"](host, *SUPPORT["STRICT"], *flags, optimization, made, "-o", directory / "native")
                assert not SUPPORT["success"](directory / "native"), path

        def refused(name, text):
            result = run(compiler, "--check", write(name, text)[0])
            # The operation is the reason, and no limit of the search.
            assert result.returncode == 3 and b"error(precision)[" in result.stderr, (name, result)

        def right(item):
            name, (text, wrong) = item
            SUPPORT["native"](compiler, host, sanitizer, *write(name, text))
            for label, old, new in wrong:
                assert text.count(old) == 1, (name, label)
                refused(f"{name}-{label}", text.replace(old, new))

        def never(item):
            name, (text, condition, answer, entered) = item
            end = "\nfn main() -> unit { unit }\n"
            noted(*write(name, text + end), place(text, condition), answer)
            for n, (old, new) in enumerate(entered):
                assert text.count(old) == 1, (name, old)
                refused(f"{name}-entered-{n}", text.replace(old, new) + end)

        def frozen(item):
            family, name, expected = item
            where, answer = expected.split()
            directory = work / f"{family}-{Path(name).stem}"
            directory.mkdir()
            noted(HERE.parent / family / f"{name}.nl", directory, where, answer)

        with ThreadPoolExecutor(4) as pool:
            list(pool.map(right, cases().items()))
            list(pool.map(never, NEVER.items()))
            list(pool.map(lambda item: SUPPORT["native"](compiler, host, sanitizer, *write(
                item[0], item[1] + "\nfn main() -> unit { unit }\n")), QUIET.items()))
            rows = json.loads((HERE / "unentered.json").read_text())
            list(pool.map(frozen, [(family, name, e) for family, names in rows.items() for name, e in names.items()]))
        # A sum that the arm needs, in a program with a call: the note names the definition alone, and once.
        path, directory = write("called", "fn f(x: u8) -> u8 {\n    assert(x < u8(7));\n    if (x < u8(9)) { x } else "
                                "{ x + u8(250) }\n}\nfn main() -> unit { let r = f(u8(3)); assert(r == u8(3)); unit }\n")
        noted(path, directory, "3:9-3:18", "false")


if __name__ == "__main__":
    main(*sys.argv[1:4])
