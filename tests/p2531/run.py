"""Call C from Pank (section 31.2), and the exported functions around it from C.

pairs.py checks what CHECK refuses. This file runs a library whose functions
call C, and gives the C compiler declarations that differ from C in one place.
"""

import os
from pathlib import Path
import re
import signal
import subprocess
import sys
from tempfile import TemporaryDirectory

import pairs

HERE = Path(__file__).resolve().parent
LIBRARY, USE = HERE / "library.nl", HERE / "use.c"
WARNINGS = ("-Wall", "-Wextra", "-Wpedantic", "-Wconversion", "-Werror")

# The numbered calls of use.c. The others that it has do not stop.
STOPS = {
    1: "move: to and from: the ranges overlap",
    2: "move: to and from: the ranges overlap",
    3: "used: l: 1: the pointer is NULL",
    4: "join: to and from: 4: the ranges overlap",
    5: "add_name: l and text: 4: the ranges overlap",
    6: "add: x and y: 4: the ranges overlap",
}
RUNS = (11, 12, 14, 15, 16, 25)
# A call has the comparison only for a pair with a write in it.
COMPARED = {"list_put", "list_join", "move", "maybe", "bump"}

LIST = "extern(c) type List;\n"
# What differs, the declaration in C, the one in Pank, and whether C accepts it.
DECLARATIONS = [
    ("same", "int f(List *l, const char *s, size_t n);", "(l: ref<write,List>, s: span<read,u8>) -> i32", True),
    ("read of T", "int f(const List *l);", "(l: ref<read,List>) -> i32", True),
    ("write of T, const", "int f(const List *l);", "(l: ref<write,List>) -> i32", True),
    ("read of T, not const", "int f(List *l);", "(l: ref<read,List>) -> i32", False),
    ("another type of C", "int f(Other *l);", "(l: ref<write,List>) -> i32", False),
    ("only a tag", "struct List2; int f(struct List2 *p);", "(l: ref<read,List>) -> i32", False),
    ("read of span, not const", "int f(char *s, size_t n);", "(s: span<read,u8>) -> i32", False),
    ("read of void, not const", "int f(void *s, size_t n);", "(s: span<read,u8>) -> i32", False),
    ("read of ref, another sign, not const", "int f(signed char *s);", "(s: ref<read,u8>) -> i32", False),
    ("read of ref, not const", "int f(int *s);", "(s: ref<read,i32>) -> i32", False),
    ("write of ref to char", "int f(char *s);", "(s: ref<write,u8>) -> i32", True),
    ("one parameter fewer", "int f(int a);", "(a: i32, b: i32) -> i32", False),
    ("one parameter more", "int f(int a, int b, int c);", "(a: i32, b: i32) -> i32", False),
    ("length to unsigned", "int f(const char *s, unsigned n);", "(s: span<read,u8>) -> i32", False),
    ("length before pointer", "int f(size_t n, const char *s);", "(s: span<read,u8>) -> i32", False),
    ("u64 to unsigned long long", "int f(unsigned long long v);", "(v: u64) -> i32", True),
    ("i32 to unsigned long long", "int f(unsigned long long v);", "(v: i32) -> i32", False),
    ("i64 to int", "int f(int v);", "(v: i64) -> i32", False),
    ("u8 to int", "int f(int v);", "(v: u8) -> i32", True),
    ("i32 to pointer", "int f(const char *v);", "(v: i32) -> i32", False),
    ("u32 to double", "int f(double v);", "(v: u32) -> i32", True),
    ("u64 to double", "int f(double v);", "(v: u64) -> i32", False),
    ("i8 span to char", "int f(const char *s, size_t n);", "(s: span<read,i8>) -> i32", True),
    ("u8 span to void", "int f(const void *s, size_t n);", "(s: span<read,u8>) -> i32", True),
    ("u32 span to int", "int f(const int *s, size_t n);", "(s: span<read,u32>) -> i32", False),
    ("u64 span to int", "int f(const int *s, size_t n);", "(s: span<read,u64>) -> i32", False),
    ("u16 span to char", "int f(const char *s, size_t n);", "(s: span<read,u16>) -> i32", False),
    ("span to pointers", "int f(const char **s, size_t n);", "(s: span<read,u8>) -> i32", False),
    # C converts every pointer to one to void. The author keeps the unit of the length.
    ("u32 span to void", "int f(const void *s, size_t n);", "(s: span<read,u32>) -> i32", True),
    # In one call, only the elements of one byte can differ in the sign.
    ("bytes and u32", "int f(const char *s, size_t n, const unsigned *v);",
     "(s: span<read,u8>, v: ref<read,u32>) -> i32", True),
    ("bytes and u32 as int", "int f(const char *s, size_t n, const int *v);",
     "(s: span<read,u8>, v: ref<read,u32>) -> i32", False),
    ("written bytes and i32", "int f(void *s, size_t n, int *v);",
     "(s: span<write,u8>, v: ref<write,i32>) -> i32", True),
    ("written bytes and i32 as unsigned", "int f(void *s, size_t n, unsigned *v);",
     "(s: span<write,u8>, v: ref<write,i32>) -> i32", False),
    ("wide bytes", "int f(unsigned short *s, size_t n, int *v);",
     "(s: span<write,u8>, v: ref<write,i32>) -> i32", False),
    ("macro of u32", "int g(const unsigned *v);\n#define f(v) g(v)", "(v: ref<read,u32>) -> i32", True),
    ("macro of u32 as int", "int g(const int *v);\n#define f(v) g(v)", "(v: ref<read,u32>) -> i32", False),
    ("bool Array", "int f(const _Bool *p);", "(p: ref<read,Array<bool,3>>) -> i32", True),
    ("long result", "long f(void);", "() -> i32", False),
    ("int result as i64", "int f(void);", "() -> i64", True),
    ("int result as u64", "int f(void);", "() -> u64", False),
    ("int result as bool", "int f(void);", "() -> bool", True),
    ("void result as i32", "void f(void);", "() -> i32", False),
    ("pointer result", "char *f(void);", "() -> u64", False),
    ("int result as unit", "int f(void);", "() -> unit", False),
    ("void result", "void f(void);", "() -> unit", True),
    ("no parameter names", "int f();", "(a: i32) -> i32", False),
    ("not declared", "int g(void);", "() -> i32", False),
    ("macro", "int g(int);\n#define f(x) (g(x) + 1)", "(a: i32) -> i32", True),
]

# A range of integers fits the C type of the same width and sign. For one byte
# the sign is free, and void fits.
TYPES = {"i8": "int8_t", "u8": "uint8_t", "i16": "int16_t", "u16": "uint16_t", "i32": "int32_t",
         "u32": "uint32_t", "i64": "int64_t", "u64": "uint64_t", "usize": "size_t"}
BYTES = ("char", "signed char", "unsigned char", "void")
SIGNS = [
    (f"{form} {access} {pank} to {in_c}",
     f"int f({'const ' if access == 'read' else ''}{in_c} *p{', size_t n' if form == 'span' else ''});",
     f"(p: {form}<{access},{pank}>) -> i32",
     in_c in BYTES if pank in ("i8", "u8") else TYPES[pank] == in_c or {pank, in_c} == {"u64", "size_t"}
     or (pank, in_c) == ("usize", "uint64_t"))
    for form in ("ref", "span") for access in ("read", "write") for pank in TYPES
    for in_c in (BYTES + ("int16_t",) if pank in ("i8", "u8") else
                 [t for t in (*TYPES.values(), "char") if t[-4:] == TYPES[pank][-4:] or t in ("size_t", "char")
                  or pank == "usize" and "64" in t])
]


def run(*command, **options):
    return subprocess.run([str(part) for part in command], stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, **options)


def succeed(*command, **options):
    result = run(*command, **options)
    assert result.returncode == 0 and not result.stderr, (command, result)


def refuse(code, status, *command):
    result = run(*command)
    assert result.returncode == status and f"[{code}]".encode() in result.stderr, (command, result)


def calls(compiler, host, sanitizer, work, *options):
    """The library, the file that reads the product's header, and the product."""
    work.mkdir()
    succeed(compiler, *options, "--emit-c-library", work / "library", LIBRARY, "--c-header", "product.h")
    assert sorted(p.name for p in work.iterdir()) == ["library.c", "library.h", "library_extern.c"]
    code = (work / "library.c").read_text()
    assert set(re.findall(r'nl_extern_apart\("(\w+)"', code)) == COMPARED
    assert "product.h" not in code
    flags = ["-std=c17", "-O2", *WARNINGS, "-D_XOPEN_SOURCE=700", f"-I{HERE}", f"-I{work}"]
    if sanitizer != "none":
        flags += ["-g", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    objects = []
    for source in (work / "library.c", work / "library_extern.c", USE):
        objects.append(work / f"{source.stem}.o")
        succeed(host, *flags, "-c", source, "-o", objects[-1])
    succeed(host, *flags, *objects, "-o", work / "use")
    succeed(work / "use")
    for number in RUNS:
        succeed(work / "use", number)
    for number, text in STOPS.items():
        result = run(work / "use", number)
        assert result.returncode == -signal.SIGABRT and \
            result.stderr.startswith(f"NewLang: {text}".encode()), (number, text, result)
    return code.split("*/", 1)[1]


def declarations(compiler, host, work):
    """The C compiler compares the two declarations, in NAME_extern.c only."""
    source, name = work / "d.nl", work / "d"
    for what, in_c, pank, accepted in DECLARATIONS + SIGNS:
        (work / "p.h").write_text("#include <stddef.h>\n#include <stdint.h>\n"
                                  "typedef struct List List;\ntypedef struct Other Other;\n" + in_c + "\n")
        parameters, result = pank[1:].split(") -> ")
        parts = parameters.replace(", ", "\n").split("\n") if parameters else []
        outer = ", ".join(("nonnull " if "ref<" in p or "span<" in p else "") + p for p in parts)
        inner = ", ".join(p.split(":")[0] for p in parts)
        source.write_text(f"{LIST}unchecked extern(c) fn f{pank};\n"
                          f"export(c) fn e({outer}) -> {result} {{ f({inner}) }}\n")
        succeed(compiler, "--emit-c-library", name, source, "--c-header", "p.h")
        succeed(host, "-std=c17", "-c", work / "d.c", "-o", work / "d.o")
        result = run(host, "-std=c17", f"-I{work}", "-c", work / "d_extern.c", "-o", work / "d.o")
        assert (result.returncode == 0) == accepted, (what, result)


def names(compiler, host, work):
    """A tag needs no header of the product, also one that cannot be read twice."""
    (work / "once.h").write_text("struct list { int n; };\nint match(const struct list *l);\n")
    source = work / "n.nl"
    source.write_text("extern(c, struct list) type List;\n"
                      "unchecked extern(c, match) fn found(l: ref<read,List>) -> i32;\n"
                      "export(c) fn e(nonnull l: ref<read,List>) -> i32 { found(l) }\n")
    succeed(compiler, "--emit-c-library", work / "n", source, "--c-header", "once.h")
    (work / "u.c").write_text('#include "n.h"\n#include "once.h"\n#include "n.h"\n'
                              "int match(const struct list *l) { return l->n; }\n"
                              "int main(void) { struct list l = {0}; return e(&l); }\n")
    succeed(host, "-std=c17", *WARNINGS, f"-I{work}", work / "n.c", work / "n_extern.c", work / "u.c",
            "-o", work / "n")
    succeed(work / "n")


def reached(compiler, work):
    """The header names the functions of C, apart those that receive only values."""
    source = work / "r.nl"
    source.write_text(LIST + """unchecked extern(c) fn plain(v: i32) -> bool;
unchecked extern(c) fn none() -> unit;
unchecked extern(c) fn object(l: ref<read,List>) -> unit;
unchecked extern(c) fn range(d: Option<span<read,u8>>) -> unit;
unchecked extern(c, twice) fn twice_value(v: u8) -> unit;
unchecked extern(c, twice) fn twice_range(v: ref<read,u8>) -> unit;
fn inner(l: ref<read,List>) -> unit { object(l); none(); }
export(c) fn both(nonnull l: ref<read,List>) -> unit { let b = plain(i32(1)); inner(l) }
export(c) fn values() -> unit { let b = plain(i32(1)); }
export(c) fn ranges() -> unit { range(Option<span<read,u8>>::None) }
export(c) fn same(nonnull v: ref<read,u8>) -> unit { twice_value(u8(1)); twice_range(v) }
export(c) fn nothing() -> unit { unit }
""")
    succeed(compiler, "--emit-c-library", work / "r", source, "--c-header", "p.h")
    header = (work / "r.h").read_text()
    found = {}
    for function, text in re.findall(r"^/\* (\w+)\n(.*?)\*/", header, re.DOTALL | re.MULTILINE):
        found[function] = tuple(
            set(line[1].split(", ")) if (line := re.search(rf"can call{kind} ((?!with)[\w, ]+)$", text, re.MULTILINE))
            else set() for kind in ("", ", with values only,"))
    assert found == {"both": ({"object"}, {"plain", "none"}), "values": (set(), {"plain"}),
                     "ranges": ({"range"}, set()), "same": ({"twice"}, set()),
                     "nothing": (set(), set())}, (found, header)
    assert header.count("twice") == 1


def command_line(compiler, work):
    source, plain = work / "c.nl", work / "plain.nl"
    source.write_text(f"{LIST}export(c) fn e() -> u8 {{ u8(1) }}\nfn main() -> unit {{ unit }}\n")
    plain.write_text("export(c) fn e() -> u8 { u8(1) }\n")
    refuse("EXTERN-HEADER", 4, compiler, "--emit-c-library", work / "c", source)
    refuse("EXTERN-HEADER", 4, compiler, "--emit-c17-to", work / "c.c", source)
    assert not list(work.glob("c*.[ch]"))
    succeed(compiler, "--check", source)
    succeed(compiler, "--emit-c-library", work / "plain", plain)
    assert not (work / "plain_extern.c").exists()
    for header in ('a"b.h', "a\nb.h", ""):
        result = run(compiler, "--emit-c-library", work / "c", source, "--c-header", header)
        assert result.returncode not in (0, -signal.SIGSEGV, -signal.SIGABRT) and result.stderr, (header, result)
    assert not list(work.glob("c*.[ch]"))


def main(compiler, host, sanitizer):
    if sanitizer == "address":
        os.environ["ASAN_OPTIONS"] = "handle_abort=0:detect_leaks=1"
    assert not pairs.main(compiler)
    with TemporaryDirectory(prefix="p2531-") as temporary:
        work = Path(temporary)
        # The assumption of the contracts leaves the comparisons before a call of C.
        assert calls(compiler, host, sanitizer, work / "check") == \
            calls(compiler, host, sanitizer, work / "assume", "--contracts=assume")
        declarations(compiler, host, work)
        names(compiler, host, work)
        reached(compiler, work)
        command_line(compiler, work)


if __name__ == "__main__":
    main(*sys.argv[1:4])
