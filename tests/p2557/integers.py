"""The left shift, the modular minus sign, and conversions between usize and mN (#2557, R4, R5 and R9).

usage: integers.py NEWLANGC CC SANITIZER

Python computes every result. Each operation runs with a value that CHECK knows and with one it does not."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
WIDTH = {"8": 8, "16": 16, "32": 32, "64": 64}
SHIFT, RANGE, TYPE = "INTEGER-SHIFT-PRECISION", "INTEGER-SHIFT-RANGE", "INTEGER-SHIFT-TYPE"
NEGATION, CONVERSION = "P5-EXPECTED-EXPRESSION", "NUMERIC-CONVERSION-TYPE"
FITS, OUTSIDE, ADD = "NUMERIC-CONVERSION-PRECISION", "NUMERIC-CONVERSION-RANGE", "INTEGER-ARITHMETIC-PRECISION"
failures = []


def values(bits):
    top = (1 << bits) - 1
    return sorted({0, 1, 2, 3, top // 3, top >> 1, (top >> 1) + 1, top - 1, top})


def runs(name, functions, results):
    """Each result is an expression, its type and its value."""
    for start in range(0, len(results), 40):
        some = results[start:start + 40]
        for wrong in (None, len(some) // 2):
            lines = [f"let r{i} = {e}; assert(r{i} == {t}({v ^ 1 if i == wrong else v}));" for i, (e, t, v) in enumerate(some)]
            with tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                (root / "a.nl").write_text(functions + "fn main() -> unit {\n" + "\n".join(lines) + "\nunit }\n")
                done = subprocess.run([newlangc, str(root / "a.nl")], capture_output=True, text=True, timeout=120)
                if done.returncode:
                    # CHECK knows a result that is always wrong.
                    if wrong is None or "ASSERT" not in done.stderr:
                        failures.append(f"{name}: {done.stderr[:300]}")
                    continue
                (root / "a.c").write_text(done.stdout)
                flags = [] if sanitizer in ("none", "") else [f"-fsanitize={sanitizer}"]
                built = subprocess.run([cc, "-std=c17", "-O1", "-Wall", "-Wno-unused", *flags, "-o", str(root / "a"),
                                        str(root / "a.c")], capture_output=True, text=True, timeout=120)
                ended = built.returncode or subprocess.run([str(root / "a")], capture_output=True, timeout=60).returncode
                if bool(ended) != (wrong is not None) or built.stderr:
                    failures.append(f"{name}: C ended with {ended}: {built.stderr[:300]}")


def refused(job):
    text, code = job
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "a.nl"
        path.write_text(text + "\nfn main() -> unit { unit }\n")
        done = subprocess.run([newlangc, "--check", str(path)], capture_output=True, text=True, timeout=120)
        if code is None and done.returncode or code and (done.returncode != 3 or f"[{code}]" not in done.stderr):
            failures.append(f"{text}: {code}: {done.returncode} {done.stderr[:200]}")


def shifts(suffix):
    bits, kind = WIDTH[suffix], "u" + suffix
    mask = (1 << bits) - 1
    body = (f"fn left(a: {kind}, n: usize) -> {kind} {{ if (n < usize({bits})) {{ a << n }} else {{ {kind}(77) }} }}\n"
            f"fn both(a: {kind}, n: usize) -> {kind} {{ if (n < usize({bits})) {{ let b = a << n; b >> n }} "
            f"else {{ {kind}(77) }} }}\n")
    counts = sorted({0, 1, bits // 2, bits - 1})
    runs(f"shift {kind}", body,
         [r for a in values(bits) for n in counts
          for r in ((f"{kind}({a}) << usize({n})", kind, a << n & mask), (f"left({kind}({a}), usize({n}))", kind, a << n & mask),
                    (f"both({kind}({a}), usize({n}))", kind, (a << n & mask) >> n))]
         + [(f"left({kind}(1), usize({bits}))", kind, 77)])


def modular(suffix):
    bits, kind = WIDTH[suffix], "m" + suffix
    mask = (1 << bits) - 1
    limit = f"if (a <= usize({mask})) {{ {kind}(a) }} else {{ {kind}(77) }}"
    body = (f"fn minus(a: {kind}) -> {kind} {{ -a }}\n"
            f"fn mixed(a: {kind}, b: {kind}) -> {kind} {{ let c = -a * -b; -{{ c - -a }} }}\n"
            f"fn number(a: {kind}) -> usize {{ usize(-a) }}\n"
            f"fn from(a: usize) -> {kind} {{ {kind + '(a)' if bits == 64 else limit} }}\n"
            f"fn around(a: {kind}) -> {kind} {{ {kind}(usize(a)) }}\n")
    some = values(bits)
    runs(f"modular {kind}", body,
         [r for a in some for r in (
             (f"-{kind}({a})", kind, -a & mask), (f"minus({kind}({a}))", kind, -a & mask),
             (f"--{kind}({a})", kind, a), (f"number({kind}({a}))", "usize", -a & mask),
             (f"usize({kind}({a}))", "usize", a), (f"{kind}(usize({a}))", kind, a),
             (f"from(usize({a}))", kind, a), (f"around({kind}({a}))", kind, a),
             (f"mixed({kind}({a}), {kind}(5))", kind, -(a * 5 + a) & mask))])


def edges():
    for suffix, bits in WIDTH.items():
        u, m, i, top = "u" + suffix, "m" + suffix, "i" + suffix, (1 << bits) - 1
        yield f"fn f(a: {u}, n: usize) -> {u} {{ a << n }}", SHIFT
        yield f"fn f(a: {u}, n: usize) -> {u} {{ if (n <= usize({bits})) {{ a << n }} else {{ a }} }}", SHIFT
        yield f"fn f(a: {u}) -> {u} {{ a << usize({bits}) }}", RANGE
        yield f"fn f(a: {u}) -> {u} {{ a << {u}(1) }}", TYPE
        for other in (m, i):
            yield f"fn f(a: {other}) -> {other} {{ a << usize(1) }}", TYPE
        # The bound of the operand gives the bound of a result that loses no bit.
        sure = f"fn f(a: {u}) -> {u} {{ if (a <= {u}({top >> 3})) {{ let b = a << usize(3); b + {u}(MORE) }} else {{ a }} }}"
        yield sure.replace("MORE", "7"), None
        yield sure.replace("MORE", "8"), ADD
        yield sure.replace(f"{top >> 3}", f"{(top >> 3) + 1}").replace("MORE", "1"), ADD
        for other in (u, i):
            yield f"fn f(a: {other}) -> {other} {{ -a }}", NEGATION
            yield f"fn f(a: {other}) -> {m} {{ {m}(a) }}", CONVERSION
            yield f"fn f(a: {m}) -> {other} {{ {other}(a) }}", CONVERSION
        yield f"fn f(a: {m}) -> {m} {{ a << usize(1) }}", TYPE
        if bits < 64:
            yield f"fn f(a: usize) -> {m} {{ {m}(a) }}", FITS
            yield f"fn f(a: usize) -> {m} {{ if (a <= usize({top + 1})) {{ {m}(a) }} else {{ {m}(0) }} }}", FITS
            yield f"fn f() -> {m} {{ {m}(usize({top + 1})) }}", OUTSIDE
            yield f"fn f(a: {m}, b: u64) -> u64 {{ let n = u64(usize(a)); if (b <= u64({(1 << 64) - 1 - top})) {{ b + n }} else {{ n }} }}", None
            yield f"fn f(a: {m}, b: u64) -> u64 {{ let n = u64(usize(a)); if (b <= u64({(1 << 64) - top})) {{ b + n }} else {{ n }} }}", ADD
    yield "fn f(a: usize) -> usize { a << usize(1) }", TYPE
    yield "fn f(a: usize) -> usize { -a }", NEGATION
    yield "fn f(a: bool) -> bool { -a }", NEGATION
    yield "fn f(a: m8) -> m16 { m16(a) }", CONVERSION
    yield "fn f(a: m8) -> i32 { let b = i32(-a); b }", CONVERSION


with ThreadPoolExecutor() as pool:
    for job in [pool.submit(f, s) for s in WIDTH for f in (shifts, modular)]:
        job.result()
    count = len(list(pool.map(refused, edges())))
print(*failures[:20], sep="\n")
print(f"{count} edges, {len(failures)} failures")
sys.exit(bool(failures))
