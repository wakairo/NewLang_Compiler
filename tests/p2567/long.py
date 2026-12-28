"""A long source ends with an answer, never with a crash (#2567).

usage: long.py NEWLANGC

The limit on the nodes of a source was once so low that it also bounded every walk over the source. Here one
construct of each kind is repeated until it is over one of the limits. The answer is acceptance, or a refusal with
a diagnostic."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]
SIZES = 100, 2000, 30000
MAIN = "fn main() -> unit { unit }\n"


def many(n, text, between=""):
    return between.join(text.replace("#", str(i)) for i in range(n))


def body(text):
    return f"fn g(a: u32) -> u32 {{ a }}\nfn f(a: u32, b: bool) -> u32 {{ {text} }}\n" + MAIN


def nested(n, left, inner, right=""):
    return left * n + inner + right * n


SHAPES = {
    "sum": lambda n: body("a" + " + a" * n),
    "and": lambda n: body("let c = b" + " && b" * n + "; a"),
    "or": lambda n: body("let c = b" + " || b" * n + "; a"),
    "equal": lambda n: body("let c = a" + " == a" * n + "; a"),
    "field": lambda n: body("let c = a" + "@x" * n + "; a"),
    "minus": lambda n: body(nested(n, "- ", "a")),
    "call": lambda n: body(nested(n, "g(", "a", ")")),
    "block": lambda n: body(nested(n, "{ ", "a", " }")),
    "if": lambda n: body(nested(n, "if (b) { ", "a", " } else { a }")),
    "type": lambda n: f"fn f(a: {nested(n, 'Option<', 'u8', '>')}) -> u8 {{ u8(1) }}\n" + MAIN,
    "arguments": lambda n: body("g(" + ", ".join("a" * n) + ")"),
    "parameters": lambda n: f"fn f({many(n, 'a#: u8', ', ')}) -> u8 {{ a0 }}\n" + MAIN,
    "fields": lambda n: f"struct S {{ {many(n, 'a#: u8', ', ')} }}\n" + MAIN,
    "variants": lambda n: f"sum S {{ {many(n, 'A#', ', ')} }}\n" + MAIN,
    "statements": lambda n: body("unit; " * n + "a"),
    "lets": lambda n: body(many(n, "let c# = a; ") + "a"),
    "chain": lambda n: body("if (a > g(u32(9))) { return a; } else { unit }; let c0 = a / u32(2); "
                            + "".join(f"let c{i + 1} = {{ c{i} / u32(2) }} + u32(1); " for i in range(n)) + "a"),
    "calls": lambda n: body("g(a); " * n + "a"),
    "returns": lambda n: body("if (b) { return a; } else { unit }; " * n + "a"),
    "loops": lambda n: body("loop (i = a) { break unit; }; " * n + "a"),
    "structs": lambda n: many(n, "struct S# { a: u8, b: u8 }\n") + MAIN,
    "sums": lambda n: many(n, "sum S# { A(u8), B }\n") + MAIN,
    "functions": lambda n: many(n, "fn f#(a: u8) -> u8 { a }\n") + MAIN,
    "foreign": lambda n: "extern(c) type T;\n" + many(n, "unchecked extern(c) fn e#(a: ref<write,T>) -> u8;\n") + MAIN,
}


def answer(shape, n):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "a.nl"
        path.write_text(SHAPES[shape](n))
        done = subprocess.run([newlangc, "--check", str(path)], capture_output=True, text=True, timeout=300)
    refused = done.returncode in (1, 3) and "error(" in done.stderr
    if not refused and (done.returncode or done.stderr):
        return f"{shape} {n}: {done.returncode}: {done.stderr[:2000]}"
    return None


with ThreadPoolExecutor(2) as pool:
    failures = list(filter(None, pool.map(lambda job: answer(*job), [(s, n) for s in SHAPES for n in SIZES])))
print(*failures, sep="\n")
print(f"{len(SHAPES) * len(SIZES)} sources, {len(failures)} failures")
sys.exit(bool(failures))
