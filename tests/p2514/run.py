"""Call exported functions from C (section 31.1), through the generated header.

The right calls run to their end. Each wrong call breaks one contract, and must
stop with a diagnostic that names the function, the argument and the check.
Each refused declaration differs from an accepted one in one place.
"""

import os
from pathlib import Path
import signal
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
LIBRARY, USE = HERE / "library.nl", HERE / "use.c"
WARNINGS = ("-Wall", "-Wextra", "-Wpedantic", "-Wconversion", "-Werror")

# The numbered calls of use.c.
STOPS = {
    1: ("cfg_find", "text", 1), 2: ("cfg_find", "text", 1), 3: ("cfg_find", "out", 1),
    4: ("text_length", "text", 1), 5: ("first_or", "flags", 1), 6: ("set_pair", "pair", 1),
    7: ("set_pair", "seen", 1),
    8: ("cfg_find", "text", 2), 9: ("copy_first", "from", 2), 10: ("copy_first", "from", 2),
    11: ("copy_first", "to", 2),
    12: ("cfg_find", "text", 3), 13: ("copy_first", "to", 3), 14: ("first_or", "d", 3),
    15: ("cfg_find", "text and out", 4), 16: ("cfg_find", "text and out", 4),
    17: ("cfg_find", "text and out", 4), 18: ("cfg_find", "text and out", 4),
    19: ("set_pair", "pair and seen", 4), 20: ("mixed", "a and b", 4), 21: ("mixed", "b and c", 4),
    22: ("copy_first", "from", 5), 23: ("copy_first", "to", 5), 24: ("first_or", "d", 5),
    25: ("cfg_find", "out", 5), 26: ("set_pair", "pair", 5),
}
FUNCTIONS = {"cfg_value_kind", "cfg_find", "text_length", "first_or", "copy_first", "set_pair",
             "mixed", "is_seven", "same_byte", "same_word", "choose",
             "next_column", "nothing", "export"}


def run(*command, **options):
    return subprocess.run([str(part) for part in command], stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, **options)


def succeed(*command, **options):
    result = run(*command, **options)
    assert result.returncode == 0 and not result.stderr, (command, result)
    return result.stdout.decode()


def generated(compiler, work, name, source, *options):
    work.mkdir(exist_ok=True)
    succeed(compiler, *options, "--emit-c-library", work / name, source)
    assert sorted(p.name for p in work.iterdir()) == [f"{name}.c", f"{name}.h"]
    return (work / f"{name}.c").read_text(), (work / f"{name}.h").read_text()


def calls(compiler, host, sanitizer, work, *options):
    """The library and its caller are separate translation units."""
    code, header = generated(compiler, work, "library", LIBRARY, *options)
    flags = ["-std=c17", "-O2", *WARNINGS]
    if sanitizer != "none":
        flags += ["-g", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    for source in (work / "library.c", USE):
        succeed(host, *flags, f"-I{work}", "-c", source, "-o", work / f"{source.stem}.o")
    succeed(host, *flags, work / "library.o", work / "use.o", "-o", work / "use")
    if sanitizer == "none":
        symbols = succeed("nm", "-g", "--defined-only", work / "library.o").split("\n")
        assert {line.split()[-1] for line in symbols if line} == FUNCTIONS, symbols
    succeed(work / "use")
    for number, (function, argument, check) in STOPS.items():
        result = run(work / "use", number)
        text = f"NewLang: {function}: {argument}: {check}: ".encode()
        assert result.returncode == -signal.SIGABRT and result.stderr.startswith(text), (
            number, text, result)
    return code, header


BODY = "{ u8(0) }"
# A refused declaration, its code, and the nearest accepted one.
REFUSED = [
    (f"fn f(x: {wrong}) -> u8 {BODY}", "EXPORT-PARAMETER", f"fn f({right}) -> u8 {BODY}")
    for wrong, right in [
        ("ref<read,u8>", "nonnull x: ref<read,u8>"),
        ("ref<write,Array<u8,2>>", "nonnull x: ref<write,Array<u8,2>>"),
        ("span<read,u8>", "nonnull x: span<read,u8>"),
        ("Array<u8,2>", "x: Option<span<read,u8>>"),
        ("unit", "x: Option<bool>"),
    ]
] + [
    (f"fn f({wrong}) -> u8 {BODY}", "EXPORT-PARAMETER", f"fn f({right}) -> u8 {BODY}")
    for wrong, right in [
        ("nonnull x: u8", "x: u8"),
        ("nonnull x: Option<u8>", "x: Option<u8>"),
        ("nonnull x: Option<span<read,u8>>", "x: Option<span<read,u8>>"),
        ("cstr x: u8", "cstr: u8"),
        ("cstr x: span<read,u8>", "nonnull cstr x: span<read,u8>"),
        ("nonnull cstr x: Option<span<read,u8>>", "cstr x: Option<span<read,u8>>"),
        ("cstr x: Option<span<write,u8>>", "x: Option<span<write,u8>>"),
        ("cstr x: Option<span<read,i8>>", "x: Option<span<read,i8>>"),
        ("nonnull cstr x: ref<read,u8>", "nonnull x: ref<read,u8>"),
    ]
] + [
    (f"fn f({wrong}) -> u8 {BODY}", "EXPORT-PARAMETER-NAME", f"fn f({right}) -> u8 {BODY}")
    for wrong, right in [
        ("int: u8", "integer: u8"),
        ("restrict: u8", "restricted: u8"),
        ("nullptr: u8", "null_pointer: u8"),
        ("size_t: u8", "size: u8"),
        ("errno: u8", "error: u8"),
        ("nonnull x: span<read,u8>, x_len: usize", "nonnull x: span<read,u8>, y_len: usize"),
        ("x_len: usize, x: Option<span<read,u8>>", "x_len: usize, y: Option<span<read,u8>>"),
        ("nonnull int: ref<read,u8>", "nonnull x: ref<read,u8>, x_len: usize"),
    ]
] + [
    (f"fn {wrong}(x: u8) -> u8 {BODY}", "EXPORT-NAME", f"fn {right}(x: u8) -> u8 {BODY}")
    for wrong, right in [
        ("main", "main_part"), ("while", "whiles"), ("typeof", "type_of"), ("memcpy", "mem_copy"),
        ("_start", "start"), ("nl_find", "find"), ("size_t", "size"), ("assert", "asserts"),
        ("stdout", "standard_output"),
    ]
] + [
    (f"fn f(x: u8) -> {wrong}", "EXPORT-RESULT", f"fn f(x: u8) -> {right}")
    for wrong, right in [
        ("Option<u8> { Option<u8>::None }", "bool { true }"),
        ("Array<u8,2> { Array<u8,2>{x, x} }", "unit { unit }"),
    ]
] + [
    # Nothing but the checks at the boundary is known about an argument.
    ("fn f(nonnull s: span<read,u8>) -> u8 { read(element(s, usize(0))) }", "SPAN-ELEMENT-BOUNDS",
     "fn f(nonnull s: span<read,u8>) -> u8 "
     "{ if (usize(0) < len(s)) { read(element(s, usize(0))) } else { u8(0) } }"),
    ("fn f(x: u8, y: u8) -> u8 { x / y }", "INTEGER-ARITHMETIC-PRECISION",
     "fn f(x: u8, y: u8) -> u8 { if (y == u8(0)) { x } else { x / y } }"),
    ("fn f(nonnull r: ref<read,u32>) -> u32 { read(r) + u32(1) }", "INTEGER-ARITHMETIC-PRECISION",
     "fn f(nonnull r: ref<read,u32>) -> u32 { let v = read(r); if (v < u32(9)) { v + u32(1) } else { v } }"),
    # Two spans of one element type can overlap.
    ("fn f(nonnull a: span<read,u8>, nonnull b: span<write,u8>) -> u8 "
     "{ if (usize(0) < len(a)) { if (usize(0) < len(b)) { let e = element(a, usize(0)); "
     "let v = read(e); if (v == u8(0)) { u8(1) } else { store(element(b, usize(0)), u8(0)); "
     "u8(9) / read(element(a, usize(0))) } } else { u8(2) } } else { u8(3) } }",
     "INTEGER-ARITHMETIC-PRECISION",
     "fn f(nonnull a: span<read,u8>, nonnull b: span<write,u8>) -> u8 "
     "{ if (usize(0) < len(a)) { if (usize(0) < len(b)) { let e = element(a, usize(0)); "
     "let v = read(e); if (v == u8(0)) { u8(1) } else { store(element(b, usize(0)), u8(0)); "
     "u8(9) / v } } else { u8(2) } } else { u8(3) } }"),
]
# The marks belong to `export(c)`, and have no meaning elsewhere.
SYNTAX = [
    ("export(d) fn f() -> unit { unit }", "EXPORT-LANGUAGE"),
    ("export(c) struct S { x: u8 }", "P11-DECLARATION"),
    ("fn f(nonnull x: ref<read,u8>) -> u8 { read(x) }", None),
    ("fn f(cstr x: span<read,u8>) -> usize { len(x) }", None),
    ("export(c) fn f(cstr nonnull x: span<read,u8>) -> usize { len(x) }", None),
]


def declarations(compiler, work):
    for i, (wrong, code, right) in enumerate(REFUSED):
        source = work / f"case{i}.nl"
        source.write_text(f"export(c) {right}\n")
        succeed(compiler, "--check", source)
        source.write_text(f"export(c) {wrong}\n")
        for action in (("--check",), ("--emit-c-library", work / "none")):
            result = run(compiler, *action, source)
            assert result.returncode in (2, 3, 4) and f"[{code}]".encode() in result.stderr, (
                wrong, code, result)
    for text, code in SYNTAX:
        source = work / "syntax.nl"
        source.write_text(text + "\n")
        result = run(compiler, "--check", source)
        assert result.returncode and (code is None or f"[{code}]".encode() in result.stderr), (
            text, result)
    assert not list(work.glob("none*"))


def artifacts(compiler, host, work):
    """The files depend on nothing but the source, the compiler and the options."""
    source = work / "copy" / "library.nl"
    source.parent.mkdir()
    source.write_bytes(LIBRARY.read_bytes())
    first = generated(compiler, work / "first", "library", LIBRARY)
    assert first == generated(compiler, work / "second", "library", source)
    assert run(compiler, "--emit-c-library", "library", "library.nl",
               cwd=source.parent).returncode == 0
    assert first == tuple((source.parent / f"library.{end}").read_text() for end in "ch")
    for text in first:
        head = text.split("*/")[0]
        assert "library.nl" in head and "sha256:" in head and "--contracts=check" in head, head
        assert str(work) not in text and str(HERE) not in text

    # A failed run leaves the earlier files alone.
    source.write_text("fn main() -> unit { unit }\n")
    result = run(compiler, "--emit-c-library", source.parent / "library", source)
    assert b"[EXPORT-NONE]" in result.stderr and result.returncode == 4, result
    assert first == tuple((source.parent / f"library.{end}").read_text() for end in "ch")
    for name in ('a"b', "a b", "", "."):
        assert run(compiler, "--emit-c-library", f"{source.parent}/{name}",
                   LIBRARY).returncode == 1

    # Two libraries share a program, and one of them calls its own exports.
    pair = work / "pair"
    pair.mkdir()
    for name, body in (("one", "u8(1)"), ("two", "one_of(u8(2))")):
        helper = "fn one_of(x: u8) -> u8 { x }\n"
        (pair / f"{name}.nl").write_text(f"{helper}export(c) fn {name}() -> u8 {{ {body} }}\n"
                                         f"export(c) fn again_{name}() -> u8 {{ {name}() }}\n")
        succeed(compiler, "--emit-c-library", pair / name, pair / f"{name}.nl")
    (pair / "main.c").write_text('#include "one.h"\n#include "two.h"\n#include "one.h"\n'
                                 "int main(void) { return !(again_one() == 1 && again_two() == 2); }\n")
    succeed(host, "-std=c17", *WARNINGS, pair / "main.c", pair / "one.c", pair / "two.c",
            "-o", pair / "both")
    succeed(pair / "both")


def unreached_types(compiler, host, work):
    """A type that only an unreached function has still needs its definition."""
    drop = "match x { None => { unit }, Some(h) => { release_heap(h); unit }, }"
    for name, declared, used, result in (
        ("sum", f"fn drop(x: Option<HeapArray<u8>>) -> unit {{ {drop} }}",
         "x: Option<u16>", "match x { None => { u8(0) }, Some(v) => { u8(1) }, }"),
        ("product", "struct H { h: HeapArray<u8> }\n"
         "fn drop(x: H) -> unit { let H { h } = x; release_heap(h) }\n"
         "struct P { a: u8 }\nfn make() -> P { P { a: u8(1) } }", "", "let p = make(); p@a"),
    ):
        source = work / f"unreached_{name}.nl"
        source.write_text(f"{declared}\nexport(c) fn f({used}) -> u8 {{ {result} }}\n")
        succeed(compiler, "--emit-c-library", work / name, source)
        succeed(host, "-std=c17", *WARNINGS, "-c", work / f"{name}.c", "-o", work / f"{name}.o")


def main(compiler, host, sanitizer):
    if sanitizer == "address":
        os.environ["ASAN_OPTIONS"] = "handle_abort=0:detect_leaks=1"
    with TemporaryDirectory(prefix="p2514-") as temporary:
        work = Path(temporary)
        checked = calls(compiler, host, sanitizer, work / "check")
        assumed = calls(compiler, host, sanitizer, work / "assume", "--contracts=assume")
        assert checked[0].split("*/", 1)[1] == assumed[0].split("*/", 1)[1]
        declarations(compiler, work)
        artifacts(compiler, host, work)
        unreached_types(compiler, host, work)


if __name__ == "__main__":
    main(*sys.argv[1:4])
