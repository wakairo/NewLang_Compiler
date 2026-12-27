"""How much a proof has to look at says nothing about the program (#2554, #2567).

usage: run.py NEWLANGC

No execution enters the arm around the element, so it is right, and one other comparison lets executions in, so
that it is wrong. More comparisons of other values change neither answer."""
import subprocess
import sys

newlangc = sys.argv[1]
OTHERS = "pqrtuvw"
ORDERS = [f"{a} <= {b}" for a in OTHERS for b in OTHERS if a != b]


def unit(chain, others, operation, first=""):
    """i < a0 <= a1 <= ... < 1, and comparisons that have nothing to do with it."""
    values = [f"a{n}" for n in range(chain)]
    conditions = [f"{values[-1]} < usize(1)"]
    conditions += [f"{a} <= {b}" for a, b in reversed(list(zip(values, values[1:])))]
    conditions += [f"i < {values[0]}", *reversed(ORDERS[:others])]
    body = first + operation
    for condition in reversed(conditions):
        body = f"if ({condition}) {{ {body} }} else {{ unit }}"
    names = ", ".join(f"{name}: usize" for name in ["i", *values, *OTHERS])
    return (f"fn f(s: span<read,u8>, {names}) -> unit {{ {body} }}\n"
            "fn main() -> unit { unit }\n")


def check(source):
    done = subprocess.run([newlangc, "--check", "/dev/stdin"], input=source, capture_output=True, text=True)
    if done.returncode == 0:
        return "accepted"
    assert done.returncode == 3, done
    return done.stderr.split("[")[1].split("]")[0]


ELEMENT = "let x = read(element(s, i)); unit"
SUM = "let x = i + usize(5); unit"
failed = 0


def expect(what, source, *wanted):
    global failed
    got = check(source)
    if got not in wanted:
        print(f"FAIL {what}: {got}, not {' or '.join(wanted)}")
        failed += 1


# An arm that nothing enters is right, and one that something enters is wrong, whatever else is compared.
for chain in range(2, 7):
    for operation, code in ((ELEMENT, "SPAN-ELEMENT-BOUNDS"), (SUM, "USIZE-ADDITION-PRECISION")):
        for others in range(0, len(ORDERS) + 1, 6):
            never = unit(chain, others, operation)
            expect(f"chain {chain}, {others} others, never", never, "accepted")
            expect(f"chain {chain}, {others} others, {code}", never.replace("(i < a0)", "(a0 < i)"), code)


# A short search combines at most eight comparisons, and the exact decision has the proof of a longer one.
def order(length, result, kind="usize"):
    names = ", ".join(f"a{n}: {kind}" for n in range(length + 1))
    known = " ".join(f"assert(a{n} <= a{n + 1});" for n in range(length))
    return f"fn f({names}) -> {kind} {{ {known} {result} }}\nfn main() -> unit {{ unit }}\n"


for length in range(1, 12):
    for kind, code in (("usize", "USIZE-SUBTRACTION-PRECISION"), ("u32", "INTEGER-ARITHMETIC-PRECISION")):
        expect(f"{length} comparisons, {kind}", order(length, f"a{length} - a0", kind), "accepted")
        expect(f"{length} comparisons the other way, {kind}", order(length, f"a0 - a{length}", kind), code)


# A comparison has at most eight values. The sum of a longer one gets a name of its own.
for count in range(2, 12):
    names = ", ".join(f"a{n}: usize" for n in range(count))
    small = " ".join(f"assert(a{n} < usize(9));" for n in range(count))
    sums = " ".join(f"let t{n} = {f't{n - 1}' if n > 1 else 'a0'} + a{n};" for n in range(1, count))
    for bound, wanted in ((f"assert(t{count - 1} <= b);", "accepted"),
                          (f"assert(b <= t{count - 1});", "USIZE-SUBTRACTION-PRECISION")):
        expect(f"{count} values, {bound}",
               f"fn f({names}, b: usize) -> usize {{ {small} {sums} {bound} b - a0 }}\n"
               "fn main() -> unit { unit }\n", wanted)

# A right program stays accepted next to the same comparisons: a proof does not need to look at them.
GUARDED = "if (i < len(s)) { let x = read(element(s, i)); unit } else { unit }"
for others in range(0, len(ORDERS) + 1, 6):
    conditions = ORDERS[:others]
    body = GUARDED
    for condition in reversed(conditions):
        body = f"if ({condition}) {{ {body} }} else {{ unit }}"
    names = ", ".join(f"{name}: usize" for name in ["i", *OTHERS])
    expect(f"right, {others} others",
           f"fn f(s: span<read,u8>, {names}) -> unit {{ {body} }}\nfn main() -> unit {{ unit }}\n", "accepted")

# The search does not find out how some divided numbers compare with another arm. That says nothing against the
# facts that are known, so a proof from these is enough.
def index(known, lines, last, *results):
    expect(f"{lines}, {known} < len(s)",
           f"fn f(s: span<read,u8>, n: usize, c: bool) -> usize {{ if (usize({known}) < len(s)) {{ unit }} else "
           f"{{ return usize(0); }}; {lines} let e = read(element(s, {last})); {last} }}\n"
           "fn main() -> unit { unit }\n", *(results or ["accepted"]))


HALF = "let w = if (c) { usize(0) } else { usize(1) / usize(2) };"
REST = "let v = n % usize(4);"
index(0, HALF, "w")
index(0, "let w = if (c) { usize(1) / usize(2) } else { usize(0) };", "w")
for first, second in ((4, 2), (2, 4), (2, 2), (4, 4)):
    index(1, f"{REST} let w = if (c) {{ v / usize({first}) }} else {{ v / usize({second}) }};", "w")
index(3, f"{REST} let w = if (c) {{ v }} else {{ v / usize(2) }};", "w")
# One less is not enough.
index(0, f"{REST} let w = if (c) {{ v / usize(4) }} else {{ v / usize(2) }};", "w", "SPAN-ELEMENT-BOUNDS")
index(2, f"{REST} let w = if (c) {{ v }} else {{ v / usize(2) }};", "w", "SPAN-ELEMENT-BOUNDS")

# Track F found these two. Nothing enters the arm around the subtraction, because v is 0 and x is at most 1, so it
# is right. With the comparison the other way the arm is entered: it is right too, and one less is wrong. The value comes back through two Returns, so that only the search bounds it.
def joined(more, condition, result):
    return ("fn same(z: usize) -> usize { if (z < usize(3)) { return z; } else { unit }; z }\n"
            f"fn f(m: usize, k: usize, c: bool, d: bool, b: u8) -> usize {{ let v = if (c) {{ usize(0) }} else {{ "
            f"let q = m / usize(2); if (m <= usize(1)) {{ q }} else {{ return usize(0); }} }}; {more} let q0 = usize(b); "
            f"let w = same(q0); if ({condition}) {{ if (k <= w) {{ {result} }} else {{ "
            "usize(0) } } else { usize(0) } }\nfn main() -> unit { unit }\n")


SECOND = "let x = if (d) { let z = v; z } else { usize(1) };"
for what, more, never, always in (("a contradiction", "", "usize(1) <= v", "v < usize(1)"),
                                  ("a proof", SECOND, "usize(2) < x", "x < usize(2)")):
    expect(f"{what}, never", joined(more, never, "usize(255) - k"), "accepted")
    expect(f"{what}, always", joined(more, always, "usize(255) - k"), "accepted")
    expect(f"{what}, one less", joined(more, always, "usize(254) - k"), "USIZE-SUBTRACTION-PRECISION")
print("FAIL" if failed else "PASS")
sys.exit(failed != 0)
