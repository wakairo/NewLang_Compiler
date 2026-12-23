"""A write at an unknown index of an Array means the same in the function that
owns the Array and in a called one, once and in a loop. No element keeps an old
fact after the write, and another Array keeps all of its own."""

from itertools import product
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


SUPPORT = runpy.run_path(str(Path(__file__).resolve().parent.parent / "p2331" / "run.py"))
OWN = "let p = Array<{t}, 3>{{{p}}}; let q = Array<{t}, 3>{{{q}}};"
P, Q = (1, 2, 3), (4, 5, 6)
# t and v are the spans of two Arrays, i is the unknown index, x the new value.
WRITES = {
    "store": "if (i < usize(3)) { store(element(t, i), x); unit } else { unit };",
    "replace": "if (i < len(t)) { let o = replace(element(t, i), x); store(element(v, i), o); unit } else { unit };",
    "two": "if (i < usize(3)) { let o = read(element(v, i)); store(element(t, i), o); store(element(v, i), x); unit } "
           "else { unit };",
    "again": "if (i < usize(3)) { let r = element(t, i); store(r, read(element(v, i))); "
             "if (i < usize(2)) { store(element(t, i + usize(1)), x); unit } else { unit }; unit } else { unit };",
}


def written(name, p, q, i, x):
    if i < 3:
        if name == "store":
            p[i] = x
        elif name == "replace":
            p[i], q[i] = x, p[i]
        elif name == "two":
            p[i], q[i] = q[i], x
        else:
            p[i] = q[i]
            if i < 2:
                p[i + 1] = x


PLACES = ("direct", "call", "nested", "whole")


def program(type_, name, place, repeated):
    value = f"{type_}({{}})".format
    spans = "let t = array_span(a); let v = array_span(b);"
    refs = f"ref<write, Array<{type_}, 3>>"
    own = OWN.format(t=type_, p=", ".join(map(value, P)), q=", ".join(map(value, Q)))
    text = f"fn step(a: {refs}, b: {refs}, i: usize, x: {type_}) -> unit {{ {spans} {WRITES[name]} unit }}\n"
    text += f"fn outer(a: {refs}, i: usize, b: {refs}, x: {type_}) -> unit {{ step(a, b, i, x); unit }}\n"

    def loans(inner, a, b):
        return f"loan_write({a}) {{ |a| loan_write({b}) {{ |b| {inner} }} }};"

    def loop(inner):
        return f"loop (i = usize(0)) {{ if (i < n) {{ {inner} continue(i + usize(1)); }} else {{ break unit; }} }}"

    calls = {"direct": f"{spans} {WRITES[name]}", "call": "step(a, b, i, x);", "nested": "outer(a, i, b, x);"}
    calls = {key: (inner + " unit", loop(inner)) for key, inner in calls.items()}
    # The loan of the formal can also stay around the whole loop.
    text += f"fn whole(a: {refs}, b: {refs}, n: usize, x: {type_}) -> unit {{ {spans} {loop(WRITES[name])}; unit }}\n"
    calls["whole"] = "", "whole(a, b, n, x); unit"
    main = ""
    for turned in (False, True):
        function = f"{place}{int(turned)}"
        a, b = ("q", "p") if turned else ("p", "q")
        ends = "".join(f"let k{o}{j} = loan_read({o}) {{ |r| read(element(array_span(r), usize({j}))) }}; "
                       f"assert(k{o}{j} == {o}{j});" for o, j in product("pq", range(3)))
        formals = ", ".join(f"{o}{j}: {type_}" for o, j in product("pq", range(3)))
        index = "n" if repeated else "i"
        text += f"fn {function}({index}: usize, x: {type_}, {formals}) -> unit {{ {own} " \
            f"{loans(calls[place][repeated], a, b)} {ends} unit }}\n"
        for count in range(5 if not repeated else 4):
            p, q = list(P), list(Q)
            first, second = (q, p) if turned else (p, q)
            for i in range(count) if repeated else (count,):
                written(name, first, second, i, 9)
            main += f"{function}(usize({count}), {value(9)}, {', '.join(map(value, p + q))});\n"
    return text + f"fn main() -> unit {{ {main} unit }}\n"


HEAD = "fn s(a: ref<write, Array<u8, 3>>, b: ref<write, Array<u8, 3>>, i: usize, x: u8) -> u8 { " \
    "let t = array_span(a); let v = array_span(b); store(element(t, usize(0)), u8(2)); store(element(v, usize(0)), u8(2)); "
WRITE = "if (i < usize(3)) { store(element(t, i), x); unit } else { unit }; "
TAIL = " }\nfn main() -> unit { unit }\n"
CALLED = "fn s(a: ref<write, Array<u8, 3>>, i: usize, x: u8) -> unit { let t = array_span(a); " + WRITE + "unit }\n" \
    "fn go(i: usize, x: u8) -> u8 { let p = Array<u8, 3>{u8(2), u8(2), u8(2)}; let q = Array<u8, 3>{u8(2), u8(2), u8(2)}; " \
    "loan_write(p) { |a| s(a, i, x) }; "
DIVISION = "let d = read(element({}, usize(0))); u8(8) / d"
READ = "let d = loan_read({}) {{ |r| read(element(array_span(r), usize(0))) }}; u8(8) / d"
ARITHMETIC = "INTEGER-ARITHMETIC-PRECISION"

KEPT = {
    "other-array": HEAD + WRITE + DIVISION.format("v") + TAIL,
    "other-array-called": CALLED + READ.format("q") + TAIL,
    # A known index of the call still names one element.
    "other-element-called": CALLED.replace("s(a, i, x)", "s(a, usize(1), x)") + READ.format("p") + TAIL,
}
REJECTED = {
    "old-fact": (HEAD + WRITE + DIVISION.format("t"), ARITHMETIC),
    "old-fact-replace": (HEAD + WRITE.replace("store(", "let o = replace(") + DIVISION.format("t"), ARITHMETIC),
    "old-fact-reference": (HEAD + "let r = element(t, usize(0)); " + WRITE + "let d = read(r); u8(8) / d", ARITHMETIC),
    "old-fact-value": (HEAD + "if (i < usize(3)) { let o = replace(element(t, i), x); u8(8) / o } else { u8(0) }",
                       ARITHMETIC),
    "old-fact-called": (CALLED + READ.format("p"), ARITHMETIC),
    "old-fact-index": (HEAD + WRITE + "let d = read(element(t, usize(0))); read(element(v, usize(d)))",
                       "SPAN-ELEMENT-BOUNDS"),
    "too-wide": (HEAD + WRITE.replace("usize(3)", "usize(4)") + "u8(0)", "SPAN-ELEMENT-BOUNDS"),
    "no-bound": (HEAD + "store(element(t, i), x); u8(0)", "SPAN-ELEMENT-BOUNDS"),
    "read-only": (HEAD.replace("a: ref<write", "a: ref<read").replace("store(element(t, usize(0)), u8(2));", "") + WRITE +
                  "u8(0)", "P3-WRITE-REF-REQUIRED"),
}


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2447-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = Path(tmp) / f"{name}.nl"
            source.write_text(text)
            return source, directory

        for type_, name, place, repeated in product(("u8", "usize"), WRITES, PLACES, (False, True)):
            if (type_ == "u8" or (name, place) == ("two", "call")) and (repeated or place != "whole"):
                SUPPORT["native"](compiler, host, sanitizer, *case(
                    f"{type_}-{name}-{place}-{'loop' if repeated else 'once'}", program(type_, name, place, repeated)))
        for name, text in KEPT.items():
            SUPPORT["native"](compiler, host, sanitizer, *case(name, text))
        for name, (text, code) in REJECTED.items():
            SUPPORT["reject"](compiler, *case(name, text + TAIL), code)


if __name__ == "__main__":
    main(*sys.argv[1:])
