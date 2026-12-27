"""What a write into one of several elements forgets, and what it keeps (#2569).

A field that was nonzero is a divisor again after one change.  Every change runs
in the same places: a span parameter, a local Array, a heap array, two ref
parameters, and the same two refs behind another function.  A change that cannot
reach the field keeps the proof.  A change that can reach it, there or through
another name for the element, loses it.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

DECLARATIONS = """struct In { x: usize, y: usize }
struct P { a: usize, b: usize, in: In }
fn p(a: usize, b: usize, x: usize) -> P { P { a: a, b: b, in: In { x: x, y: usize(7) } } }
fn set(r: ref<write,usize>, v: usize) -> unit { store(r, v) }
fn set_a(r: ref<write,P>, v: usize) -> unit { store(r@a, v) }
fn set_b(r: ref<write,P>, v: usize) -> unit { store(r@b, v) }
fn set_y(r: ref<write,P>, v: usize) -> unit { let z = r@in; store(z@y, v) }
fn far_a(r: ref<write,P>, v: usize) -> unit { set_a(r, v) }
fn far_b(r: ref<write,P>, v: usize) -> unit { set_b(r, v) }
fn whole(r: ref<write,P>, v: usize) -> unit { store(r, p(v, v, v)) }
fn back(r: ref<write,P>, v: usize) -> unit {
    let k = read(r); let P { a, b, in } = k; store(r, P { a: v, b: b, in: in })
}
fn far_back(r: ref<write,P>, v: usize) -> unit { back(r, v) }
fn mixed(r: ref<write,P>, v: usize) -> unit {
    let k = read(r); let P { a, b, in } = k; store(r, P { a: b, b: a, in: in })
}
"""
LOOP = "loop (k = usize(0)) { if (k < n) { %s; continue(k + usize(1)); } else { break unit; } }"
# q and p are refs to elements that can be the same one.
KEEPS = {
    "nothing": "unit",
    "field": "store(p@a, n)",
    "same-element": "store(q@a, n)",
    "inner": "let z = p@in; store(z@y, n)",
    "replace": "let z = replace(p@a, n)",
    "call": "set_a(p, n)",
    "call-field": "set(p@a, n)",
    "call-far": "far_a(p, n)",
    "call-inner": "set_y(p, n)",
    "call-back": "back(p, n)",
    "call-far-back": "far_back(p, n)",
    "arm-back": "if (n < usize(3)) { back(p, n) } else { unit }",
    "back": "let k = read(p); let P { a, b, in } = k; store(p, P { a: n, b: b, in: in })",
    "arm": "if (n < usize(3)) { store(p@a, n); unit } else { unit }",
    "arm-call": "if (n < usize(3)) { set_a(p, n) } else { unit }",
    "arm-return": "if (n < usize(3)) { store(p@b, n); return unit; } else { unit }",
    "loop": LOOP % "store(p@a, k)",
    "loop-call": LOOP % "far_a(p, k)",
}
LOSES = {
    "field": "store(p@b, n)",
    "same-element": "store(q@b, n)",
    "inner-package": "store(p, P { a: n, b: n, in: In { x: n, y: n } })",
    "replace": "let z = replace(p@b, n)",
    "call": "set_b(p, n)",
    "call-field": "set(p@b, n)",
    "call-far": "far_b(p, n)",
    "call-whole": "whole(p, n)",
    "call-mixed": "mixed(p, n)",
    "other-element": "let k = read(p); store(q, k)",
    "arm": "if (n < usize(3)) { store(p@b, n); unit } else { unit }",
    "loop": LOOP % "store(p@b, k)",
    "loop-call": LOOP % "far_b(p, k)",
}
# A later pass reads what an earlier one wrote.
LOOP_BODY = """let old = read(q@b);
    if (old != usize(0)) {
        loop (k = usize(0)) { if (k < n) {
            let now = read(q@b); let z = usize(20) / now; store(p@%s, k); continue(k + usize(1));
        } else { break unit; } }
    } else { unit }"""
BODY = """let old = read(q@b);
    if (old != usize(0)) {
        let m = q@in; let x = read(m@x);
        if (x != usize(0)) {
            %s;
            let now = read(q@b); let one = usize(20) / now; assert(now == old);
            let again = q@in; let y = read(again@x); let two = usize(20) / y; assert(y == x);
            let all = read(q); let part = all@in; let v = part@x; let three = usize(20) / v; assert(v == x)
        } else { unit }
    } else { unit }"""
PLACES = ("span", "local", "heap", "refs", "relay")


def program(place, body):
    refs = "let q = element(t, j); let p = element(t, i); "
    text, use = DECLARATIONS, refs + body
    if place in ("refs", "relay"):
        text += f"fn on(q: ref<write,P>, p: ref<write,P>, n: usize) -> unit {{ {body} }}\n"
        text += "fn relay(q: ref<write,P>, p: ref<write,P>, n: usize) -> unit { on(q, p, n) }\n"
        use = f"{'on' if place == 'refs' else 'relay'}(element(t, j), element(t, i), n)"
    act = f"if (i < len(t)) {{ if (j < len(t)) {{ {use} }} else {{ unit }} }} else {{ unit }}"
    inside = f"let t = array_span(w); {act}"
    if place == "heap":
        go = ("let a = match try_heap_array<P>(usize(2)) { None => { return unit; }, Some(h) => { h }, };\n"
              "    loan_write(a) { |w| let t = array_span(w); if (usize(2) == len(t)) { store(element(t, usize(0)), c); "
              "store(element(t, usize(1)), d) } else { unit } };\n"
              f"    loan_write(a) {{ |w| {inside} }};\n    release_heap(a)")
    elif place == "local":
        go = f"let a = Array<P,2>{{c, d}}; loan_write(a) {{ |w| {inside} }}"
    else:
        text += f"fn act(t: span<write,P>, i: usize, j: usize, n: usize) -> unit {{ {act} }}\n"
        go = "let a = Array<P,2>{c, d}; loan_write(a) { |w| act(array_span(w), i, j, n) }"
    calls = " ".join(f"go(p(usize(1), usize(2), usize(3)), p(usize(4), usize({b}), usize(6)), usize({i}), usize({j}), n);"
                     for i, j, b in ((0, 0, 5), (0, 1, 5), (1, 0, 0), (1, 1, 0)))
    return (f"{text}fn go(c: P, d: P, i: usize, j: usize, n: usize) -> unit {{\n    {go}\n}}\n"
            f"fn all(n: usize) -> unit {{ {calls} unit }}\n"
            "fn main() -> unit { all(usize(0)); all(usize(4)) }\n")


# Two parameters can name the same elements, and an index can be another one.
SPANS = (DECLARATIONS + "fn f(s: span<write,P>, t: span<write,P>, i: usize, n: usize) -> unit {\n"
         "    if (i < len(s)) { if (i < len(t)) { if (n < len(t)) { let q = element(t, i); let old = read(q@b);\n"
         "    if (old != usize(0)) { %s; let z = usize(20) / now; unit }\n"
         "    else { unit } } else { unit } } else { unit } } else { unit }\n}\n"
         "fn g(t: span<write,P>, i: usize, n: usize) -> unit { f(t, t, i, n) }\nfn main() -> unit { unit }\n")
# One way out of a function, or of a loop, can know or write what another does not.
OUT = (DECLARATIONS + "fn h(p: ref<write,P>, n: usize) -> unit { %s }\n"
       "fn f(p: ref<write,P>, n: usize) -> unit { h(p, n); let now = read(p@a); let z = usize(20) / now; unit }\n"
       "fn main() -> unit { unit }\n")
OUT_OPTION = OUT.replace("h(p: ref<write,P>, n: usize) -> unit", "h(p: ref<write,P>, n: usize) -> Option<usize>").replace(
    "h(p, n);", "let g = h(p, n);")
BACK = "let k = read(p); let P { a, b, in } = k; store(p, P { a: a, b: n, in: in })"
CASES = [
    (True, "ways-out-both-nonzero", OUT % "if (n > usize(1)) { store(p@a, usize(3)); return unit; } "
     "else { store(p@a, n + usize(1)); return unit; }"),
    (False, "ways-out-return-return", OUT % "if (n > usize(1)) { store(p@a, usize(3)); return unit; } "
     "else { store(p@a, usize(0)); return unit; }"),
    (False, "ways-out-return-end", OUT % "if (n > usize(1)) { store(p@a, usize(0)); return unit; } "
     "else { unit }; store(p@a, usize(3))"),
    (False, "ways-out-end-return", OUT % "if (n > usize(1)) { store(p@a, usize(3)); return unit; } "
     "else { unit }; store(p@a, usize(0))"),
    (False, "ways-out-option", OUT_OPTION % "if (n > usize(1)) { store(p@a, usize(3)); return Option<usize>::Some(n); } "
     "else { store(p@a, usize(0)); return Option<usize>::None; }"),
    (False, "ways-out-known-on-one", OUT % (
        "let v = read(p@a); if (v != usize(0)) { unit } else { store(p@b, n); return unit; }; " + BACK)),
    (False, "ways-out-of-loop", OUT % (
        "let v = read(p@a); loop (m = usize(0)) { if (m < n) { if (v != usize(0)) { unit } "
        "else { store(p@b, n); break unit; }; " + BACK + "; continue(m + usize(1)); } else { break unit; } }")),
    (True, "spans-other-field", SPANS % "let p = element(s, i); store(p@a, n); let now = read(q@b)"),
    (False, "spans-same-field", SPANS % "let p = element(s, i); store(p@b, n); let now = read(q@b)"),
    (True, "same-index", SPANS % "let p = element(t, i); let now = read(p@b)"),
    (False, "other-index", SPANS % "let p = element(t, n); let now = read(p@b)"),
    (False, "other-span", SPANS % "let p = element(s, i); let now = read(p@b)"),
    (False, "other-field", SPANS % "let now = read(q@a)"),
    (True, "package", SPANS % "store(q@a, n); let k = read(q); let now = k@b"),
    (False, "package-other-field", SPANS % "let k = read(q); let now = k@a"),
    (False, "package-same-field", SPANS % "store(q@b, n); let k = read(q); let now = k@b"),
    (False, "copied-elements", SPANS % "if (len(t) == len(s)) { copy_elements(t, s) } else { unit }; let now = read(q@b)"),
    (False, "written-by-c", "unchecked extern(c) fn poke(p: span<write,u32>) -> unit;\n"
     "fn f(t: span<write,u32>, i: usize) -> unit { if (i < len(t)) { let q = element(t, i); let old = read(q); "
     "if (old != u32(0)) { poke(t); let now = read(q); let z = u32(20) / now; unit } else { unit } } else { unit } }\n"
     "fn main() -> unit { unit }\n"),
]


def main():
    compiler, cc, sanitizer = sys.argv[1:4]
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    wrong = []
    with tempfile.TemporaryDirectory() as work:
        source, c, run = (Path(work) / name for name in ("case.nl", "case.c", "case"))

        def check(name, text, good, whole=False):
            source.write_text(text)
            answer = subprocess.run([compiler, "--check", source], capture_output=True, text=True, timeout=60)
            if (answer.returncode == 0) != good or not good and not (
                    "USIZE-DIVISION-NONZERO" in answer.stderr or "INTEGER-ARITHMETIC-PRECISION" in answer.stderr):
                wrong.append(f"{name}: {answer.returncode} {answer.stderr[:200]}")
            elif whole:
                c.write_text(subprocess.run([compiler, source], capture_output=True, text=True, check=True).stdout)
                subprocess.run([cc, "-std=c17", "-O1", *flags, c, "-o", run], check=True)
                if subprocess.run([run], timeout=60).returncode:
                    wrong.append(f"{name}: wrong run")

        for place in PLACES:
            for name, change in KEEPS.items():
                if name == "arm-return" and place in ("local", "heap"):
                    continue  # a loan body cannot return from the function
                check(f"keeps {name} {place}", program(place, BODY % change), True, place in ("local", "relay"))
            for name, change in LOSES.items():
                check(f"loses {name} {place}", program(place, BODY % change), False)
            check(f"loop keeps {place}", program(place, LOOP_BODY % "a"), True, True)
            check(f"loop loses {place}", program(place, LOOP_BODY % "b"), False)
        for good, name, text in CASES:
            check(name, text, good)
    print("\n".join(wrong) or "ok")
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())
