"""A checked function can be used by every call that keeps its contract (issue 2524).

Each accepted unit is also run, and asserts the values it gives. Next to it
stands a unit that breaks the contract, with the code and the line it gets.
"""

import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent


def unit(body):
    return f"fn main() -> unit {{ {body} unit }}\n"


def array(kind, values):
    return f"Array<{kind},{len(values)}>{{{', '.join(f'{kind}({v})' for v in values)}}}"


def after(kind, values, call, wanted):
    """Run call with the span s of an array, and compare its elements."""
    reads = "".join(f"let v{i} = loan_read(a) {{ |r| read(element(array_span(r), usize({i}))) }}; "
                    f"assert(v{i} == {kind}({v})); " for i, v in enumerate(wanted))
    return unit(f"let a = {array(kind, values)}; "
                f"loan_write(a) {{ |r| let s = array_span(r); {call} }}; {reads}")


# An exchange can put the same value back where it was.
REVERSE = """fn reverse(s: span<write,u16>) -> unit {
    let end = loop (low = usize(0), high = len(s)) {
        if (low < high) {
            let last = high - usize(1);
            if (low < last) {
                swap(element(s, low), element(s, last));
                continue(low + usize(1), last);
            } else { break low; }
        } else { break low; }
    };
    unit
}
"""
ENDS = """fn ends(s: span<write,u16>) -> unit {
    let n = len(s);
    if (usize(1) < n) { swap(element(s, usize(0)), element(s, n - usize(1))); unit }
    else { unit }
}
fn through(s: span<write,u16>) -> unit { ends(s) }
"""
SAME = """fn same(s: span<write,u16>, flag: bool) -> unit {
    if (usize(0) < len(s)) {
        if (flag) { swap(element(s, usize(0)), element(s, usize(0))); unit } else { unit }
    } else { unit }
}
"""


def exchanges():
    for values in ([], [7], [7, 8], [7, 8, 9], [7, 7]):
        turned = values[::-1]
        yield REVERSE + after("u16", values, "reverse(s)", turned), None
        yield ENDS + after("u16", values, "ends(s)", turned), None
        yield ENDS + after("u16", values, "through(s)", turned), None
        yield SAME + after("u16", values, "same(s, true)", values), None
    # The caller must not take an element for unchanged.
    use = "let x = loan_read(a) { |r| read(element(array_span(r), usize(0))) }; let t = " + \
        array("u8", [1, 2]) + ";\nlet y = loan_read(t) { |r| read(element(array_span(r), usize(x))) };"
    for values, right in (([1, 5], False), ([1], True)):
        yield (ENDS + unit(f"let a = {array('u16', values)}; "
                           f"loan_write(a) {{ |r| ends(array_span(r)) }}; {use}"),
               None if right else ("SPAN-ELEMENT-BOUNDS", 8))
    yield (REVERSE.replace("element(s, last)", "element(s, high)") + unit(""),
           ("SPAN-ELEMENT-BOUNDS", 6))


# A struct in an array behind a reference changes at a known index as well.
PAIR = "struct Pair { a: u16, b: u16 }\n"


def elements():
    for at in (0, 2):
        change = (f"fn change(all: ref<write,Array<Pair,3>>) -> unit {{\n"
                  f"let s = array_span(all); store(element(s, usize({at})), Pair {{ a: u16(9), b: u16(8) }}) }}\n"
                  "fn twice(all: ref<write,Array<Pair,3>>) -> unit { change(all); change(all) }\n")
        reads = "".join(
            f"let v{i} = loan_read(t) {{ |r| read(element(array_span(r), usize({i}))) }}; "
            f"assert(v{i}@a == u16({9 if i == at else i})); assert(v{i}@b == u16({8 if i == at else 5})); "
            for i in range(3))
        three = ", ".join(f"Pair {{ a: u16({i}), b: u16(5) }}" for i in range(3))
        yield (PAIR + change + unit(f"let t = Array<Pair,3>{{{three}}}; "
                                    f"loan_write(t) {{ |r| twice(r) }}; {reads}"), None)
    yield PAIR + change.replace("usize(2)", "usize(3)") + unit(""), ("SPAN-ELEMENT-BOUNDS", 3)


# A narrowing follows from the relations that a sum already uses.
def narrowings():
    text = """fn total(s: span<read,u8>, limit: usize) -> u32 {
    let n = len(s);
    if (n <= limit) { unit } else { return u32(0); };
    if (limit <= usize(4294967295)) { unit } else { return u32(0); };
    loop (at = usize(0), last = u32(0)) {
        if (at < n) { let next = at + usize(1);
            continue(next, u32(next)); } else { break last; }
    }
}
"""
    call = unit("let a = " + array("u8", [1] * 7) + "; "
                "let r = loan_read(a) { |p| total(array_span(p), usize(7)) }; assert(r == u32(7));")
    yield text + call, None
    yield text.replace("4294967295", "4294967296") + call, ("NUMERIC-CONVERSION-PRECISION", 7)
    yield text.replace("n <= limit", "limit <= n") + call, ("NUMERIC-CONVERSION-PRECISION", 7)
    signed = text.replace("u32", "i32")
    yield signed.replace("4294967295", "2147483647") + call.replace("u32", "i32"), None
    yield signed.replace("4294967295", "2147483648") + call.replace("u32", "i32"), (
        "NUMERIC-CONVERSION-PRECISION", 7)


# u8(b) and byte(x) are total in every function (section 5.6).
def octets():
    trip = ("fn there(x: u8) -> byte { byte(x) }\nfn back(b: byte) -> u8 { u8(b) }\n"
            "fn field(p: Both) -> u8 { u8(p@b) }\nstruct Both { b: byte, x: u8 }\n")
    yield trip + unit("""loop (i = u8(0)) {
        let b = there(i); let x = back(b); let y = u8(byte(i));
        let z = field(Both { b: b, x: u8(1) });
        assert(x == i); assert(y == i); assert(z == i);
        if (i < u8(255)) { continue(i + u8(1)); } else { break unit; } };"""), None
    shift = """fn shift(s: span<write,byte>, first: u8) -> u8 {
    loop (i = usize(0), held = first) {
        if (i < len(s)) {
            let next = u8(read(element(s, i)));
            store(element(s, i), byte(held));
            continue(i + usize(1), next);
        } else { break held; }
    }
}
"""
    yield shift + unit("let a = Array<byte,2>{byte(u8(254)), byte(u8(3))}; "
                       "let r = loan_write(a) { |p| shift(array_span(p), u8(200)) }; "
                       "assert(r == u8(3)); "
                       "let x = loan_read(a) { |p| u8(read(element(array_span(p), usize(0)))) }; "
                       "let y = loan_read(a) { |p| u8(read(element(array_span(p), usize(1)))) }; "
                       "assert(x == u8(200)); assert(y == u8(254));"), None
    # Both conversions of one byte are one number.
    bound = ("fn next(b: byte, c: byte) -> u8 {\n"
             "if (u8(b) < u8(255)) {\nu8(b) + u8(1) } else { u8(0) } }\n"
             + unit("let x = next(byte(u8(254)), byte(u8(255))); assert(x == u8(255));"))
    yield bound, None
    yield bound.replace("u8(b) +", "u8(c) +"), ("INTEGER-ARITHMETIC-PRECISION", 3)
    yield bound.replace("< u8(255)", "<= u8(255)"), ("INTEGER-ARITHMETIC-PRECISION", 3)
    for source, name, result, code in (
            ("bool", "u8", "u8", "NUMERIC-CONVERSION-TYPE"),
            ("byte", "usize", "usize", "NUMERIC-CONVERSION-TYPE"),
            ("byte", "i8", "i8", "NUMERIC-CONVERSION-TYPE"),
            ("usize", "byte", "byte", "NUMERIC-CONVERSION-TYPE"),
            ("byte", "byte", "byte", "NUMERIC-CONVERSION-TYPE")):
        yield f"fn f(v: {source}) -> {result} {{ {name}(v) }}\n" + unit(""), (code, 1)
    yield "fn f(v: byte) -> u8 { u8(v, v) }\n" + unit(""), ("P3-ARITY", 1)
    yield "fn f(v: u8) -> byte { byte(v, v) }\n" + unit(""), ("P3-ARITY", 1)
    yield "fn f(v: byte) -> u8 { v }\n" + unit(""), ("P8-BODY-RESULT", 1)


def run(*command):
    return subprocess.run([str(part) for part in command], stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=60)


def refused(result, path, code, line):
    assert result.returncode == 3 and not result.stdout, result
    first = result.stderr.splitlines()[0]
    assert first.startswith(f"{path}:{line}:") and f"[{code}]" in first, (code, line, first)


def values(compiler, host, sanitizer, work, cases):
    flags = ["-std=c17", "-O2", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    counts = [0, 0]
    for text, wrong in cases:
        source = work / "unit.nl"
        source.write_text(text)
        check, emit = run(compiler, "--check", source), run(compiler, source)
        counts[wrong is not None] += 1
        if wrong:
            refused(check, source, *wrong)
            refused(emit, source, *wrong)
            continue
        assert check.returncode == emit.returncode == 0, (text, check, emit)
        (work / "unit.c").write_text(emit.stdout)
        built = run(host, *flags, work / "unit.c", "-o", work / "unit")
        assert built.returncode == 0, (text, built)
        ran = run(work / "unit")
        assert ran.returncode == 0 and not ran.stderr, (text, ran)
    assert all(counts), counts
    return counts


def exported(compiler, work):
    """An exported function changes nothing for main, which is still checked."""
    source, library = work / "unit.nl", work / "library"
    owner = "struct LiveTail { owned_ptr: ptr<LinkCell>, owned_allocation: Allocation, owned_domain: LifetimeDomain }\n"
    plain = owner + (HERE.parent / "p1013" / "production" / "mixed_distinct_direct.nl").read_text()
    extra = "export(c) fn both(nonnull s: span<write,u8>, x: u8) -> u8 { x }\n"
    for text in (plain, extra + plain, extra * 2):
        text = text.replace("both", "other", 1) if text == extra * 2 else text
        source.write_text(text)
        checked = run(compiler, "--check", source)
        assert checked.returncode == 0 and not checked.stderr, (text, checked)
        made = run(compiler, "--emit-c-library", library, source)
        assert (made.returncode == 0) == (extra[:9] in text), made
    # The library does not run main, but both commands check it.
    source.write_text(extra + "fn main() -> unit {\n" + "let a = " + array("u8", [1]) + ";\n"
                      "let x = loan_read(a) { |r| read(element(array_span(r), usize(1))) }; unit }\n")
    for options in (("--check",), ("--emit-c-library", library)):
        refused(run(compiler, *options, source), source, "SPAN-ELEMENT-BOUNDS", 4)


def entries(compiler, work):
    """A unit without an entry has its types and definitions checked (section 28.1)."""
    source = work / "unit.nl"
    right = "fn half(x: u8) -> u8 { x / u8(2) }\n"
    for text in (right, "struct S { x: u8 }\n" + right, "sum E { A, B }\n" + right,
                 "fn main(x: u8) -> unit { unit }\n" + right):
        source.write_text(text)
        assert run(compiler, "--check", source).returncode == 0, text
        assert run(compiler, source).returncode != 0, text
        source.write_text(text.replace("/ u8(2)", "/ u8(0)"))
        refused(run(compiler, "--check", source), source, "INTEGER-DIVISOR-ZERO", text.count("\n"))


def lines(compiler, work):
    """The faulty line does not depend on names. The calls stand apart from it."""
    source = work / "unit.nl"
    faulty = ("fn NAME(s: span<read,u8>, at: usize) -> u8 {\n    read(element(s, at))\n}\n"
              "fn middle(s: span<read,u8>) -> u8 {\n    NAME(s, usize(9))\n}\n"
              + unit("let a = " + array("u8", [1]) + "; let x = loan_read(a) { |r| middle(array_span(r)) };"))
    for name in ("a_read", "l_read", "n_read", "z_read"):
        source.write_text(faulty.replace("NAME", name))
        result = run(compiler, "--check", source)
        refused(result, source, "SPAN-ELEMENT-BOUNDS", 2)
        assert result.stderr.splitlines()[1:] == [
            "note: needed here: at must be below len(s); "
            "compare it in an if before this, and choose what the other branch does",
            "note: or, if other values are a mistake that must stop the program, "
            "write before this statement: assert(at < len(s));",
        ], result
    # The end of the block where the owner is left, and not the whole block.
    source.write_text("fn left() -> unit {\n    match try_heap_array<u8>(usize(8)) {\n"
                      "        None => { unit },\n        Some(w) => {\n            unit\n        },\n    }\n}\n"
                      + unit("left();"))
    refused(run(compiler, "--check", source), source, "P5-SCOPE-OBLIGATION", 6)
    # The operand of a lifecycle operation.
    source.write_text("struct Two { a: u8, b: u8 }\nfn main() -> unit {\n    match try_allocate_one<u8>() {\n"
                      "        None => { unit },\n        Some(one) => {\n"
                      "            let OneBacking { allocation, raw } = one;\n"
                      "            let slot = into_slot<Two>(raw);\n            unit\n        },\n    }\n}\n")
    refused(run(compiler, "--check", source), source, "P4-SLOT-SIZE", 7)


def called(compiler, work):
    """What only one call breaks names the line, and then each call in turn."""
    source = work / "called.nl"
    source.write_text("""sum Signal { Idle, Reading(u8) }
fn revise(output: ref<write,Signal>, value: Signal) -> Signal { replace(output, value) }
fn relay(output: ref<write,Signal>) -> Signal {
    revise(output, Signal::Idle) }
""" + unit("""let input = Signal::Reading(u8(23));
loan_write(input) { |w|
match w { Idle => { unit },
Reading(held) => { let previous = relay(w); read(held); unit }, } };"""))
    result = run(compiler, "--check", source)
    refused(result, source, "P6-OCCURRENCE-CONFLICT", 2)
    notes = result.stderr.splitlines()[1:]
    assert all(note.endswith(": note: while checking this call") for note in notes), result
    assert [int(note.split(":")[1]) for note in notes] == [4, 8], result


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2524-") as temporary:
        work = Path(temporary)
        for group in (exchanges, elements, narrowings, octets):
            right, wrong = values(compiler, host, sanitizer, work, group())
            print(f"{group.__name__}: {right} right and {wrong} wrong units", flush=True)
        for group in (exported, entries, lines, called):
            group(compiler, work)
            print(f"{group.__name__}: ok", flush=True)


if __name__ == "__main__":
    os.environ.setdefault("ASAN_OPTIONS", "detect_leaks=0")
    main(*sys.argv[1:])
