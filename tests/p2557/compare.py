"""What a comparison with another variable says about a number (#2557, sections 25.11 and 34.7).

usage: compare.py NEWLANGC CC SANITIZER

`if (a <= b)` bounds `a` by the largest value of `b`. Each case adds or subtracts the largest constant that is
right on that edge, and its twin takes one more. The right ones also run at the bound."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
BITS = {"i16": 16, "i32": 32, "i64": 64}
# the expression of b, the type of l, and the least and the largest value of b
OTHER = {
    "{T}(l)": (("u8", 0, 255), ("i8", -128, 127)),
    "{T}(l) + {T}(3)": (("u8", 3, 258), ("i8", -125, 130)),
    "{T}(l) * {T}(2)": (("u8", 0, 510), ("i8", -256, 254)),
    "{T}(-1) - {T}(l)": (("u8", -256, -1), ("i8", -128, 127)),
    "l": (("{T}", None, None),),
}
OPPOSITE = {"<": ">=", "<=": ">", ">": "<=", ">=": "<", "==": "!=", "!=": "=="}
SWAPPED = {"<": ">", "<=": ">=", ">": "<", ">=": "<=", "==": "==", "!=": "!="}


def edge(op, least, most, low, high):
    """The least and the largest a for which a OP b holds with some b of low..high."""
    return {"<": (least, high - 1), "<=": (least, high), ">": (low + 1, most), ">=": (low, most),
            "==": (low, high), "!=": (least, most)}[op]


def cases(name, expression, source):
    kind, low, high = source
    kind = kind.format(T=name)
    most = (1 << BITS[name] - 1) - 1
    least = -most - 1
    if low is None:
        low, high = least, most
    for op, arm, side, sign in product(OPPOSITE, (0, 1), (0, 1), "+-"):
        test = f"b {SWAPPED[op]} a" if side else f"a {op} b"
        first, last = edge(OPPOSITE[op] if arm else op, least, most, low, high)
        room = most - last if sign == "+" else first - least
        for extra in (0, 1):
            if room + extra > most:
                if extra:
                    continue
                room = most
            taken = f"a {sign} {name}({room + extra})"
            arms = ("a", taken) if arm else (taken, "a")
            text = (f"(a: {name}, l: {kind}) -> {name} {{ let b = {expression.format(T=name)}; "
                    f"if ({test}) {{ {arms[0]} }} else {{ {arms[1]} }} }}")
            at = last if sign == "+" else first
            yield extra, text, (at, at + room if sign == "+" else at - room)


SPANS = "fn use(s: span<read, u8>, t: span<read, u8>) -> i32 {{ {0} }}\nfn main() -> unit {{ unit }}\n"
GUARDED = "if ({0} < usize(100)) {{ i32({1}) * i32(21691754) }} else {{ i32(0) }}"
LENGTH = {
    "twice": (GUARDED.format("len(s)", "len(s)"), True),
    "one too many": (GUARDED.format("len(s)", "len(s)").replace("754", "755"), False),
    "name then again": ("let l = len(s); " + GUARDED.format("len(s)", "l"), True),
    "again then name": ("let l = len(s); " + GUARDED.format("l", "len(s)"), True),
    "copy of the span": ("let u = s; " + GUARDED.format("len(u)", "len(s)"), True),
    "another span": (GUARDED.format("len(t)", "len(s)"), False),
    "the longer one": ("if (len(s) >= usize(1)) { let u = subspan(s, usize(1), len(s) - usize(1)); "
                       + GUARDED.format("len(u)", "len(s)") + " } else { i32(0) }", False),
    "other arm": ("if (len(s) >= usize(100)) { i32(0) } else { i32(len(s)) * i32(21691754) }", True),
    "assert": ("let ok = len(s) < usize(100); assert(ok); i32(len(s)) * i32(21691754)", True),
    "one of two spans": ("let u = if (len(t) < usize(5)) { s } else { t }; " + GUARDED.format("len(u)", "len(s)"), False),
    "a loop that changes the span": ("loop (u = s) { if (len(u) < usize(100)) { break i32(len(s)) * i32(21691754); } "
                                     "else { continue(subspan(u, usize(1), len(u) - usize(1))); } }", False),
    "a loop that keeps the span": ("loop (n = u8(0)) { if (len(s) < usize(100)) { break i32(len(s)) * i32(21691754); } "
                                   "else { if (n < u8(9)) { continue(n + u8(1)); } else { return i32(0); } } }", True),
}
# No call takes these arms, and the numbers around them contradict their condition. One fact still proves the operation.
ARMS = "fn f(x: u8, y: u8) -> u8 {{ {0} u8(0) }}\nfn main() -> unit {{ unit }}\n"
CONTRARY = {
    "above another number": ("let v = y / u8(16); if (y < v) { let z = x / v; unit } else { unit };", True),
    "not below another number": ("let v = y / u8(16); if (y <= v) { let z = x / v; unit } else { unit };", False),
    "above by a shift": ("let v = y >> usize(4); if (y < v) { let z = x % v; unit } else { unit };", True),
    "one fact of two": ("assert(x < y); let v = y % u8(1); if (y <= v) { let z = v / y; unit } else { unit };", True),
    "the other fact alone": ("let v = y % u8(1); if (y <= v) { let z = v / y; unit } else { unit };", False),
    "after the arm": ("let a = u8(1) / u8(8); let b = if (a < u8(200)) { u8(1) / u8(3) } else { a }; let w = a - b;", True),
    "after the other arm": ("let a = u8(1) / u8(8); let b = if (y < u8(200)) { u8(1) / u8(3) } else { u8(1) }; let w = a - b;", False),
}
failures = []


def check(path, text):
    path.write_text(text)
    return subprocess.run([newlangc, "--check", str(path)], capture_output=True, text=True, timeout=120)


def group(job):
    name, expression, source = job
    where = f"{name} {expression} {source[0]}"
    good, calls = [], []
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "a.nl"
        for extra, text, (at, result) in cases(name, expression, source):
            if extra:
                done = check(path, "fn f" + text + "\nfn main() -> unit { unit }\n")
                if done.returncode != 3 or "INTEGER-ARITHMETIC-PRECISION" not in done.stderr:
                    failures.append(f"{where}: accepted or another reason: {text} {done.stderr[:200]}")
                continue
            good.append(f"fn f{len(good)}{text}\n")
            calls.append((len(good) - 1, at, result))
        lines = []
        for number, at, result in calls:
            low, high = source[1:]
            # Some b makes the edge possible. A call that takes the other arm gives a back.
            for l in {"u8": (0, 255), "i8": (-128, 127)}.get(source[0], (at,)):
                kind = source[0].format(T=name)
                lines.append(f"let r{len(lines)} = f{number}({name}({at}), {kind}({l})); "
                             f"assert(r{len(lines)} == {name}({result}) || r{len(lines)} == {name}({at}));")
        for start in range(0, len(lines), 32):
            some = lines[start:start + 32]
            used = "".join(g for i, g in enumerate(good) if any(f"= f{i}(" in line for line in some))
            path.write_text(used + "fn main() -> unit { " + "\n".join(some) + " unit }\n")
            done = subprocess.run([newlangc, str(path)], capture_output=True, text=True, timeout=120)
            if done.returncode:
                failures.append(f"{where}: refused: {done.stderr[:300]}")
                continue
            (Path(directory) / "a.c").write_text(done.stdout)
            flags = [] if sanitizer in ("none", "") else [f"-fsanitize={sanitizer}"]
            built = subprocess.run([cc, "-std=c17", "-O1", "-w", *flags, "-o", f"{directory}/a", f"{directory}/a.c"],
                                   capture_output=True, text=True, timeout=120)
            if built.returncode or subprocess.run([f"{directory}/a"], capture_output=True, timeout=60).returncode:
                failures.append(f"{where}: the C program fails: {built.stderr[:300]}")


jobs = [(name, expression, source) for name in BITS for expression, sources in OTHER.items() for source in sources]
with ThreadPoolExecutor() as pool:
    list(pool.map(group, jobs))
with tempfile.TemporaryDirectory() as directory:
    for name, (body, right) in LENGTH.items():
        done = check(Path(directory) / "a.nl", SPANS.format(body))
        if (done.returncode == 0) != right or not right and "error(precision)" not in done.stderr:
            failures.append(f"length, {name}: {done.returncode} {done.stderr[:200]}")
    for name, (body, right) in CONTRARY.items():
        done = check(Path(directory) / "a.nl", ARMS.format(body))
        if (done.returncode == 0) != right or not right and "error(precision)" not in done.stderr:
            failures.append(f"contrary, {name}: {done.returncode} {done.stderr[:200]}")
print(*failures[:20], sep="\n")
print(f"{len(jobs)} groups, {len(LENGTH)} lengths, {len(CONTRARY)} contrary arms, {len(failures)} failures")
sys.exit(bool(failures))
