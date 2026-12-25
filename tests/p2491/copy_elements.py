"""Copy the elements of one span to another (section 25.6a).

The accepted programs run and assert what they copied. Each refused program
differs from an accepted one in one place.
"""

import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

WARNINGS = ("-Wall", "-Wextra", "-Wpedantic", "-Wconversion", "-Werror")

HELPERS = """struct P { x: i32, y: bool }
fn append_at(to: span<write,u8>, at: usize, from: span<read,u8>) -> bool {
    let n = len(from);
    if (at <= len(to)) {
        let room = len(to) - at;
        if (n <= room) { copy_elements(subspan(to, at, n), from); true } else { false }
    } else { false }
}
fn same(to: span<write,u8>, from: span<read,u8>) -> unit {
    if (len(to) == len(from)) { copy_elements(to, from); } else { };
}
fn shorter(to: Option<span<write,u8>>, from: span<read,u8>) -> usize {
    match to { None => { usize(0) }, Some(a) => {
        let n = if (len(a) < len(from)) { len(a) } else { len(from) };
        copy_elements(subspan(a, usize(0), n), subspan(from, usize(0), n));
        n
    }, }
}
"""


def program(body):
    """`s` is the span of an array of 1 to 5."""
    return HELPERS + ("fn main() -> unit { let a = Array<u8,5>{u8(1), u8(2), u8(3), u8(4), u8(5)};\n"
                      "loan_write(a) { |r| let s = array_span(r);\n" + body + "\n}; }\n")


def part(start, length):
    return f"subspan(s, usize({start}), usize({length}))"


def holds(*values):
    return "".join(f"let e{i} = read(element(s, usize({i}))); assert(e{i} == u8({v}));\n"
                   for i, v in enumerate(values))


def zero(index):
    return f"store(element(s, usize({index})), u8(0)); "


def use(index):
    """The element is an index, which only its known value proves."""
    return f"let k = usize(read(element(s, usize({index})))); let v = read(element(s, k));"


ACCEPTED = {
    "up": program(f"copy_elements({part(1, 4)}, {part(0, 4)});" + holds(1, 1, 2, 3, 4)),
    "down": program(f"copy_elements({part(0, 4)}, {part(1, 4)});" + holds(2, 3, 4, 5, 5)),
    "self": program("copy_elements(s, s);" + holds(1, 2, 3, 4, 5)),
    "empty": program(f"copy_elements({part(0, 0)}, {part(5, 0)});" + holds(1, 2, 3, 4, 5)),
    "append": program(f"let t = append_at(s, usize(1), {part(0, 4)}); assert(t);"
                      f"let u = append_at(s, usize(2), {part(0, 4)}); let w = if (u) {{ u8(1) }} else {{ u8(0) }}; assert(w == u8(0));"
                      f"let v = append_at(s, usize(5), {part(0, 0)}); assert(v);" + holds(1, 1, 2, 3, 4)),
    "same": program(f"same({part(0, 2)}, {part(3, 2)}); same({part(0, 2)}, {part(1, 3)});"
                    + holds(4, 5, 3, 4, 5)),
    "options": program(
        f"let n = shorter(Option<span<write,u8>>::Some({part(1, 2)}), {part(2, 3)});"
        "let z = shorter(Option<span<write,u8>>::None, s);"
        "assert(n == usize(2)); assert(z == usize(0));" + holds(1, 3, 4, 4, 5)),
    "reference": program(f"let e = element(s, usize(0)); copy_elements({part(0, 1)}, {part(4, 1)});"
                         "let v = read(e); assert(v == u8(5));"),
    "loop": program(f"loop (i = usize(0)) {{ if (i < usize(4)) {{ copy_elements({part(1, 4)}, {part(0, 4)});"
                    " continue(i + usize(1)); } else { break unit; } };" + holds(1, 1, 1, 1, 1)),
    "shadow": "fn copy_elements(a: u8, b: u8) -> u8 { b }\n"
              "fn main() -> unit { let v = copy_elements(u8(1), u8(2)); assert(v == u8(2)); }\n",
    "heap": """fn main() -> unit { match try_heap_array<u16>(usize(40)) { None => { unit }, Some(h) => {
    let b = h;
    loan_write(b) { |r| let s = array_span(r);
        store(element(s, usize(1)), u16(7));
        copy_elements(subspan(s, usize(2), usize(30)), subspan(s, usize(1), usize(30)));
        let v = read(element(s, usize(2))); assert(v == u16(7));
        let w = read(element(s, usize(3))); assert(w == u16(0));
    };
    release_heap(b); unit }, } }
""",
    "structs": """struct P { x: i32, y: bool }
fn main() -> unit { let a = Array<P,2>{P { x: i32(1), y: true }, P { x: i32(5), y: false }};
    let b = Array<P,2>{P { x: i32(8), y: false }, P { x: i32(9), y: true }};
    loan_write(a) { |r| loan_read(b) { |q| copy_elements(array_span(r), array_span(q)); };
        let p = read(element(array_span(r), usize(1))); let x = p@x; let y = p@y;
        assert(x == i32(9)); assert(y);
    }; }
""",
    "arrays": """fn main() -> unit { let a = Array<Array<bool,2>,2>{Array<bool,2>{true, false}, Array<bool,2>{false, true}};
    loan_write(a) { |r| let s = array_span(r);
        copy_elements(subspan(s, usize(0), usize(1)), subspan(s, usize(1), usize(1)));
        let p = read(element(s, usize(0)));
        let y = loan_read(p) { |q| read(element(array_span(q), usize(1))) }; assert(y);
    }; }
""",
    # What the copy does not write is still known.
    "other element": program(zero(1) + f"copy_elements({part(0, 1)}, {part(4, 1)});" + use(1)),
    "earlier value": program(zero(0) + use(0) + f"copy_elements({part(0, 1)}, {part(4, 1)});"
                             " let w = read(element(s, k)); assert(w == u8(5));"),
}

# A loop that copies three elements at a time keeps its start at most n. The other one ends with the count to copy.
IN_LOOPS = """fn by_three(to: span<write,u8>, from: span<read,u8>, n: usize) -> usize {
    if (n > len(to)) { return usize(0); } else { unit };
    if (n > len(from)) { return usize(0); } else { unit };
    loop (p = usize(0)) {
        let left = n - p;
        if (left == usize(0)) { break p; } else { unit };
        let k = if (left < usize(3)) { left } else { usize(3) };
        copy_elements(subspan(to, p, k), subspan(from, p, k));
        continue(p + k);
    }
}
fn trimmed(to: span<write,u8>, from: span<read,u8>, n: usize) -> usize {
    if (n > len(to)) { return usize(0); } else { unit };
    if (n > len(from)) { return usize(0); } else { unit };
    let k = loop (m = n) {
        if (m > usize(0)) {
            if (read(element(from, m - usize(1))) == u8(0)) { continue(m - usize(1)); } else { break m; }
        } else { break m; }
    };
    copy_elements(subspan(to, usize(0), k), subspan(from, usize(0), k));
    k
}
"""
ACCEPTED["in loops"] = IN_LOOPS + """fn main() -> unit {
    let a = Array<u8,5>{u8(1), u8(2), u8(3), u8(4), u8(5)}; let b = Array<u8,5>{u8(9), u8(8), u8(7), u8(0), u8(0)};
    loan_write(a) { |r| loan_read(b) { |q| let s = array_span(r); let t = array_span(q);
        let n = trimmed(s, t, usize(5)); assert(n == usize(3));
""" + holds(9, 8, 7, 4, 5) + """
        let m = by_three(s, t, usize(5)); assert(m == usize(5));
        let last = read(element(s, usize(4))); assert(last == u8(0));
        let z = by_three(s, t, usize(6)); assert(z == usize(0));
    }; }; }
"""


def in_loops(old, new):
    assert old in IN_LOOPS, old
    return IN_LOOPS.replace(old, new, 1) + "fn main() -> unit { unit }\n"


FORMALS = "fn f(a: span<write,u8>, b: span<read,u8>) -> unit { "
REST = " }\nfn main() -> unit { unit }\n"
AFTER = {
    "after": f"copy_elements({part(0, 1)}, {part(4, 1)}); ",
    "after the last": f"copy_elements({part(3, 2)}, {part(0, 2)}); ",
    "after an if": f"let c = read(element(s, usize(3))); if (c == u8(4)) {{ copy_elements({part(0, 1)}, {part(4, 1)}); }} else {{ }}; ",
    "after a loop": f"loop (i = usize(0)) {{ if (i < usize(2)) {{ copy_elements({part(0, 1)}, {part(4, 1)}); continue(i + usize(1)); }} else {{ break unit; }} }}; ",
    "after a call": f"same({part(0, 1)}, {part(4, 1)}); ",
}
REFUSED = {
    "length": (program(f"copy_elements({part(0, 3)}, {part(1, 4)});"), "SPAN-COPY-LENGTH"),
    "unknown length": (FORMALS + "copy_elements(a, b);" + REST, "SPAN-COPY-LENGTH"),
    "at most": (FORMALS + "if (len(b) <= len(a)) { copy_elements(a, b); } else { };" + REST,
                "SPAN-COPY-LENGTH"),
    "at least": (FORMALS + "if (len(a) <= len(b)) { copy_elements(a, b); } else { };" + REST,
                 "SPAN-COPY-LENGTH"),
    "other arm": (FORMALS + "if (len(a) == len(b)) { } else { copy_elements(a, b); };" + REST,
                  "SPAN-COPY-LENGTH"),
    "read only": (FORMALS + "if (len(a) == len(b)) { copy_elements(b, a); } else { };" + REST,
                  "SPAN-COPY-WRITE"),
    "type": (FORMALS.replace("read,u8", "read,i8")
             + "if (len(a) == len(b)) { copy_elements(a, b); } else { };" + REST, "P3-TYPE-MISMATCH"),
    "arity": (program("copy_elements(s);"), "P3-ARITY"),
    "reference": (program("copy_elements(r, s);"), "SPAN-LOAN-REQUIRED"),
    "number": (program("copy_elements(s, u8(1));"), "SPAN-LOAN-REQUIRED"),
    "local name": (program("let copy_elements = u8(1); copy_elements(s, s);"), "P3-NOT-CALLABLE"),
    "sum": ("fn main() -> unit { let a = Array<Option<u8>,1>{Option<u8>::None};\n"
            "loan_write(a) { |r| let s = array_span(r); copy_elements(s, s); }; }\n", "SPAN-COPY-ELEMENT"),
} | {
    # The old value of a written element proves nothing.
    name: (program(zero(index) + copy + use(index)), "SPAN-ELEMENT-BOUNDS")
    for (name, copy), index in zip(AFTER.items(), (0, 4, 0, 0, 0))
} | {
    "in a loop": (program(zero(0) + f"loop (i = usize(0)) {{ if (i < usize(2)) {{ {use(0)} "
                          f"copy_elements({part(0, 1)}, {part(4, 1)}); continue(i + usize(1)); }} else {{ break unit; }} }};"),
                  "SPAN-ELEMENT-BOUNDS"),
    "loop, other count": (in_loops("subspan(from, p, k)", "subspan(from, p, left)"), "SPAN-COPY-LENGTH"),
    "loop, too far": (in_loops("continue(p + k)", "continue(p + usize(3))"), "USIZE-SUBTRACTION-PRECISION"),
    "loop, no guard": (in_loops("if (n > len(from)) { return usize(0); } else { unit };", ""), "SPAN-SUBSPAN-BOUNDS"),
    "loop, result": (in_loops("subspan(from, usize(0), k)", "subspan(from, usize(0), n)"), "SPAN-COPY-LENGTH"),
}


def run(*command):
    return subprocess.run([str(part) for part in command], stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)


def main(compiler, host, sanitizer):
    if sanitizer == "address":
        os.environ["ASAN_OPTIONS"] = "detect_leaks=1"
    flags = ["-std=c17", "-O2", *WARNINGS]
    if sanitizer != "none":
        flags += ["-g", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with TemporaryDirectory(prefix="p2491-") as temporary:
        source, code, binary = (Path(temporary) / name for name in ("case.nl", "case.c", "case"))
        for name, text in ACCEPTED.items():
            source.write_text(text)
            result = run(compiler, source)
            assert result.returncode == 0 and not result.stderr, (name, result.stderr)
            code.write_bytes(result.stdout)
            for command in ((host, *flags, code, "-o", binary), (binary,)):
                result = run(*command)
                assert result.returncode == 0 and not result.stderr, (name, result)
        for name, (text, reason) in REFUSED.items():
            source.write_text(text)
            result = run(compiler, "--check", source)
            assert result.returncode and f"[{reason}]".encode() in result.stderr, (name, reason, result)


if __name__ == "__main__":
    main(*sys.argv[1:4])
