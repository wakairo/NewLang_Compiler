"""A name for the value that a replace takes out changes neither the answer nor the result (section 27.5)."""

from itertools import product
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import INDEX, part  # noqa: E402

HEAD = """struct Pair { a: u8, b: u8 }
fn pick(p: usize) -> u8 { if (p < usize(4)) { u8(6) } else { u8(9) } }
fn same(p: usize) -> u8 { u8(7) }
"""
# The new value in turn p, from the state (a, b) before it.
VALUES = {
    "literal": ("u8(5)", lambda p, a, b: 5),
    "constant function": ("same(p)", lambda p, a, b: 7),
    "if": ("if (p < usize(4)) { u8(6) } else { u8(9) }", lambda p, a, b: 6 if p < 4 else 9),
    "function": ("pick(p)", lambda p, a, b: 6 if p < 4 else 9),
    "other field": ("o@a", lambda p, a, b: a),
    "own field": ("o@b", lambda p, a, b: b),
}
# What the turn does with the old value: nothing, read its name, or keep it in the other field.
WRITES = {
    "unnamed": "loan_write(o@b) {{ |w| replace(w, {v}) }};",
    "read before": "let old = o@b; loan_write(o@b) {{ |w| replace(w, {v}) }};",
    "named": "let old = loan_write(o@b) {{ |w| replace(w, {v}) }};",
    "named, value first": "let v = {v}; let old = loan_write(o@b) {{ |w| replace(w, v) }};",
    "named and read": "let v = {v}; let old = loan_write(o@b) {{ |w| replace(w, v) }}; let copy = old; copy;",
    "kept": "let v = {v}; let old = loan_write(o@b) {{ |w| replace(w, v) }}; "
            "loan_write(o@a) {{ |w| replace(w, old) }};",
    "kept, read before": "let v = {v}; let old = o@b; loan_write(o@b) {{ |w| replace(w, v) }}; "
                         "loan_write(o@a) {{ |w| replace(w, old) }};",
}
LIMIT = 5
TURNS = (0, 1, LIMIT)
# The loop ends with its state, or takes the last value out as it leaves.
ENDS = {
    "state": ("p", lambda a, b: (b, a, b)),
    "last old value": ("last", lambda a, b: (b, a, 200)),
}


def loop(write, value, turns, end):
    leave = "let last = loan_write(o@b) { |w| replace(w, u8(200)) }; " if end == "last old value" else ""
    return (f"let r = loop (p = usize({LIMIT - turns})) {{ if (p < usize({LIMIT})) {{ "
            f"{WRITES[write].format(v=VALUES[value][0])} continue(p + usize(1)); }} "
            f"else {{ {leave}break {ENDS[end][0]}; }} }};")


def model(write, value, turns, end):
    a, b = 1, 2
    for p in range(LIMIT - turns, LIMIT):
        old, b = b, VALUES[value][1](p, a, b)
        if write.startswith("kept"):
            a = old
    r, a, b = ENDS[end][1](a, b)
    return a, b, LIMIT if end == "state" else r


def run(*command):
    return subprocess.run([str(part) for part in command], capture_output=True, timeout=120)


def succeed(*command):
    result = run(*command)
    assert result.returncode == 0 and not result.stderr, (command, result)


def values(compiler, host, sanitizer, work):
    """Every way to write the old value down gives the values of the model."""
    functions, checks = [], []
    for number, (write, value, turns, end) in part(enumerate(product(WRITES, VALUES, TURNS, ENDS))):
        body = f"let o = Pair {{ a: u8(1), b: u8(2) }}; {loop(write, value, turns, end)}"
        for place, (result, kind, want) in enumerate(zip(
                ("o@a", "o@b", "r"), ("u8", "u8", "usize" if end == "state" else "u8"),
                model(write, value, turns, end))):
            functions.append(f"export(c) fn f{number}_{place}() -> {kind} {{ {body} {result} }}\n")
            checks.append(f"    if (f{number}_{place}() != {want})\n"
                          f"        return puts(\"{write}, {value}, {turns}, {end}, {result}\"), 1;\n")
    sources = []
    # One program for each part keeps a program within the limits of the compiler.
    for start in range(0, len(functions), 60):
        source = work / f"v{start}.nl"
        source.write_text(HEAD + "".join(functions[start:start + 60]))
        succeed(compiler, "--emit-c-library", work / f"v{start}", source)
        sources.append(work / f"v{start}.c")
    (work / "use.c").write_text("#include <stdio.h>\n" +
                                "".join(f'#include "{s.stem}.h"\n' for s in sources) +
                                "int main(void)\n{\n" + "".join(checks) + "    return 0;\n}\n")
    flags = () if sanitizer == "none" else (f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all")
    succeed(host, "-std=c17", "-O1", *flags, f"-I{work}", *sources, work / "use.c", "-o", work / "use")
    result = run(work / "use")
    assert result.returncode == 0 and not result.stderr, result


def places(compiler, host, work):
    """In main, in a function and after an allocation, C follows what CHECK accepts."""
    allocation = ("match try_allocate_one<u8>() { None => { unit }, Some(b) => { "
                  "let OneBacking { allocation, raw } = b; deallocate(allocation, raw); unit }, };")
    count = 0
    for write, value, end in product(WRITES, VALUES, ENDS):
        body = f"let o = Pair {{ a: u8(1), b: u8(2) }}; {loop(write, value, 3, end)}"
        for text in (f"fn main() -> unit {{ {body} unit }}\n",
                     f"fn go() -> unit {{ {body} unit }}\nfn main() -> unit {{ go() }}\n",
                     f"fn main() -> unit {{ {allocation} {body} unit }}\n",
                     f"fn main() -> unit {{ {body} {allocation} unit }}\n"):
            source = work / "p.nl"
            source.write_text(HEAD + text)
            succeed(compiler, "--check", source)
            succeed(compiler, "--emit-c17-to", work / f"p{count}.c", source)
            count += 1
    succeed(host, "-std=c17", "-fsyntax-only", *(work / f"p{i}.c" for i in range(count)))


def facts(compiler, work):
    """The name has the bounds of the value that every turn finds, not of one of them."""
    source = work / "f.nl"
    for first, new, index, accepted in ((3, 2, "old", True), (2, 9, "old", False), (9, 2, "old", False),
                                        (9, 2, "o@b", True), (2, 9, "o@b", False)):
        for value in (f"u8({new})", f"if (p < usize(2)) {{ u8({new}) }} else {{ u8({new}) }}"):
            source.write_text(HEAD + "fn go() -> unit { let s = Array<u8,4>{u8(0), u8(0), u8(0), u8(0)}; "
                              f"let o = Pair {{ a: u8(1), b: u8({first}) }}; "
                              f"let r = loop (p = usize(0)) {{ if (p < usize(4)) {{ let v = {value}; "
                              "let old = loan_write(o@b) { |w| replace(w, v) }; "
                              f"let i = {index}; loan_read(s) {{ |q| read(element(array_span(q), usize(i))) }}; "
                              "continue(p + usize(1)); } else { break p; } }; unit }\nfn main() -> unit { go() }\n")
            result = run(compiler, "--check", source)
            code = re.findall(rb"\[([\w-]+)\]", result.stderr)
            assert (result.returncode == 0) if accepted else (result.returncode == 3 and
                                                              code == [b"SPAN-ELEMENT-BOUNDS"]), \
                (first, new, index, value, result)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2543-") as temporary:
        work = Path(temporary)
        values(compiler, host, sanitizer, work)
        if INDEX == 0:
            places(compiler, host, work)
            facts(compiler, work)


if __name__ == "__main__":
    main(*sys.argv[1:4])
