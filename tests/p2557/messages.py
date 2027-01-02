"""What a diagnostic says about a program that is refused although it is not wrong (#2557).

usage: messages.py NEWLANGC

A limit says what it counts and where it is. The program at the limit is accepted, and so is the form that the
message suggests."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]
MAIN = "fn main() -> unit { unit }\n"


def names(n, text):
    return ", ".join(text.format(i) for i in range(n))


def many(n, text):
    return " ".join(text.format(i) for i in range(n))


def arms(n):
    return "fn f(a: u32) -> u32 { " + many(n, "if (a < u32({0})) {{ return a; }} else {{ unit }};") + " a }\n" + MAIN


def lets(n, name="f"):
    return f"fn {name}() -> unit {{ " + many(n, "let v{0} = u32(1);") + " unit }\n" + MAIN * (name == "f")


# 603 syntax nodes in each function.
def long(n):
    return "".join(f"fn f{i}() -> unit {{ " + many(200, "let v{0} = u32(1);") + " unit }\n" for i in range(n)) + MAIN


# A call of this function adds 17 values to its caller.
WIDE = ("struct W { " + many(16, "f{0}: u32,") + " }\nfn f(x: u32) -> W { W { " + many(16, "f{0}: x,") + " } }\n")


def calls(n, name="main"):
    return f"fn {name}() -> unit {{ " + many(n, "let r{0} = f(u32({0}));") + " unit }\n"


PAIR = "struct P { a: u32, b: u32 }\n"
# text of the message, the program over the limit, its line, the program at the limit, the suggested form
LIMITS = {
    "fields": ("a struct has more than 16 fields; put some of them into another struct",
               "struct S { " + names(17, "v{0}: u32") + " }\n" + MAIN, 1,
               "struct S { " + names(16, "v{0}: u32") + " }\n" + MAIN,
               PAIR + "struct S { p: P, " + names(15, "v{0}: u32") + " }\n" + MAIN),
    "variants": ("a sum has more than 64 variants",
                 "sum S { " + names(65, "V{0}(u32)") + " }\n" + MAIN, 1,
                 "sum S { " + names(64, "V{0}(u32)") + " }\n" + MAIN, None),
    "parameters": ("a function has more than 128 parameters; put some of them into a struct",
                   "fn f(" + names(129, "v{0}: u32") + ") -> u32 { v0 }\n" + MAIN, 1,
                   "fn f(" + names(128, "v{0}: u32") + ") -> u32 { v0 }\n" + MAIN,
                   PAIR + "fn f(p: P, " + names(127, "v{0}: u32") + ") -> u32 { v0 }\n" + MAIN),
    "functions": ("a unit has more than 1024 functions",
                  many(1024, "fn f{0}() -> unit {{ unit }}\n") + MAIN, 1025,
                  many(1023, "fn f{0}() -> unit {{ unit }}\n") + MAIN, None),
    "loop": ("a loop has more than 16 parameters; put some of them into a struct",
             "fn f() -> u32 { loop (" + names(17, "v{0} = u32(0)") + ") { break v0; } }\n" + MAIN, 1,
             "fn f() -> u32 { loop (" + names(16, "v{0} = u32(0)") + ") { break v0; } }\n" + MAIN,
             PAIR + "fn f() -> u32 { loop (p = P { a: u32(0), b: u32(0) }, " + names(15, "v{0} = u32(0)")
             + ") { break v0; } }\n" + MAIN),
    "arms": (None, None, 0, arms(100), None),
    "calls in a loop": (None, None, 0, "fn f(a: u32) -> u32 { a }\nfn main() -> unit { loop (i = u32(0)) { "
                        "if (i < u32(200)) { let r = f(i); continue(i + u32(1)); } else { break unit; } } }\n", None),
    "values": ("one entry and all of its calls have more than 4096 values; make the calls in a loop, or move some of "
               "them to another function",
               WIDE + calls(400), 3, WIDE + calls(100),
               WIDE + calls(100, "a") + calls(100, "b") + "fn main() -> unit { a(); b(); a(); b(); unit }\n"),
    # Each let has three operations and three syntax nodes.
    "operations": ("one body has more than 4096 operations; move some of them to another function",
                   lets(1500), 1, lets(1300), lets(1300) + lets(1300, "g")),
    "nodes": ("the source has more than 65536 syntax nodes", long(110), 109, long(108), None),
}
NO_ENTRY = "executable requires fn main() -> unit; --emit-c-library makes a C library of export(c) functions"
ENTRY = "a program starts at fn main() -> unit, and this main returns another type"
failures = []


def run(text, *options):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "a.nl"
        path.write_text(text)
        done = subprocess.run([newlangc, *options, str(path)], capture_output=True, text=True, timeout=120)
        return done.returncode, done.stderr


def accepted(name, text):
    for options in (("--check",), ()):
        code, error = run(text, *options)
        if code:
            failures.append(f"{name}: refused: {error.strip()[:200]}")


def limit(name):
    message, over, line, *good = LIMITS[name]
    if over:
        code, error = run(over, "--check")
        first = error.partition("\n")[0]
        if code != 3 or not first.endswith("-LIMIT]: " + message) or f"a.nl:{line}:" not in first:
            failures.append(f"{name}: {code}: {first[:300]}")
    for text in filter(None, good):
        accepted(name, text)


def entry(result):
    text = f"\nfn main() -> {result[0]} {{ {result[1]} }}\n"
    code, _ = run(text, "--check")
    refused, error = run(text)
    first = error.partition("\n")[0]
    if code or refused != 4 or not first.endswith("V1-BACKEND-UNSUPPORTED]: " + ENTRY) or "a.nl:2:4-2:8" not in first:
        failures.append(f"main of {result[0]}: {code} {refused}: {first[:300]}")


def no_entry(text):
    """A file of functions is a library, and the message says how to make one."""
    code, _ = run(text, "--check")
    refused, error = run(text)
    if code or refused != 4 or "[C17-ENTRY-SIGNATURE]: " + NO_ENTRY not in error:
        failures.append(f"without a main: {code} {refused}: {error[:300]}")


with ThreadPoolExecutor() as pool:
    list(pool.map(limit, LIMITS))
    list(pool.map(entry, (("bool", "true"), ("u8", "u8(3)"), ("i32", "i32(3)"), ("u32", "u32(3)"))))
accepted("main of unit", MAIN)
for functions in ("fn f(n: u8) -> u8 { n }\n", "export(c) fn f(n: u8) -> u8 { n }\n",
                  "sum S { A, B(u8) }\nfn f(s: S) -> u8 { match s { A => { u8(0) }, B(n) => { n }, } }\n"):
    no_entry(functions)
print(*failures, sep="\n")
print(f"{len(LIMITS)} limits, {len(failures)} failures")
sys.exit(bool(failures))
