"""`unchecked ref_from_ptr` in a function that is given the pointer, and in a loop (#2557).

usage: unchecked.py NEWLANGC CC SANITIZER [OTHER...]

What a call knows to be false is refused, whatever other calls of the function know. What nothing proves is accepted,
and the C says which `unchecked` it is and which calls rely on it. The promise proves nothing: not a pointer, not a
value, not the next use of the same pointer. The work always has two nodes, b with k = 2 and a with k = 1, where b
leads to a. The two are in one Domain, or b is in one of its own.

Each OTHER is the same compiler, which goes by the summaries at another size of a program. It says the same of each."""
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402

newlangc, cc, sanitizer, *others = sys.argv[1:]
FLAGS = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
if sanitizer != "none":
    FLAGS += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]

NODE = "struct L { next: Option<ptr<L>>, k: u8 }\n"
STABLE = "s: ref<read,LifetimeDomain>"
NONE = "Option<ptr<L>>::None"


def free(name, domain):
    return (f"let {name}e = loan_exclusive_read({domain}) {{ |z| destroy({name}, z) }};\n"
            f"let {name}f = erase_slot<L>({name}e);\n")


def program(functions, use, two=False, ended=False):
    """`ended` ends b before the use."""
    own = "e" if two else "d"
    other = "finalize_domain(e);" if two else ""
    return NODE + functions + f"""fn work(n: usize) -> unit {{
let d = lifetime_domain(); {"let e = lifetime_domain();" if two else ""}
match try_allocate_one<L>() {{
None => {{ {other} finalize_domain(d); }},
Some(g) => {{
let OneBacking {{ allocation: aa, raw: ar }} = g;
let sa = into_slot<L>(ar);
let a = loan_read(d) {{ |s| initialize(sa, L {{ next: {NONE}, k: u8(1) }}, s) }};
match try_allocate_one<L>() {{
None => {{ {free("a", "d")} {other} finalize_domain(d); deallocate(aa, af); }},
Some(h) => {{
let OneBacking {{ allocation: ba, raw: br }} = h;
let sb = into_slot<L>(br);
let b = loan_read({own}) {{ |s| initialize(sb, L {{ next: Option<ptr<L>>::Some(a), k: u8(2) }}, s) }};
{free("b", own) if ended else ""}{use}
{"" if ended else free("b", own)}{free("a", "d")}{other} finalize_domain(d); deallocate(ba, bf); deallocate(aa, af);
}},
}}
}},
}}
}}
fn main() -> unit {{ work(usize(1)); work(usize(3)); unit }}
"""


def lent(body, domain="d"):
    return f"let x = loan_read({domain}) {{ |s| {body} }};"


def gives(body, value):
    return lent(body) + f" let y = {value}; assert(x == y);"


# Nobody knows which of the two p is, or q in the second and later iterations.
P = "let p = if (n < usize(2)) { a } else { b }; "
R = "let r = unchecked ref_from_ptr(read, p, s); "


def each(body):
    return lent("loop (c = Option<ptr<L>>::Some(b), n = u8(0)) { match c { None => { break n; }, Some(q) => { "
                "if (n < u8(9)) { let r = unchecked ref_from_ptr(read, q, s); " + body +
                " continue(read(r@next), n + u8(1)); } else { break n; } }, } }")


KEY = f"fn key(p: ptr<L>, {STABLE}) -> u8 {{ let r = unchecked ref_from_ptr(read, p, s); read(r@k) }}\n"
MID = KEY + f"fn mid(p: ptr<L>, {STABLE}) -> u8 {{ key(p, s) }}\n"
COUNT = f"""fn count(head: Option<ptr<L>>, {STABLE}) -> usize {{
loop (cur = head, n = usize(0)) {{ match cur {{
None => {{ break n; }},
Some(p) => {{ assert(n < usize(1000)); {R} continue(read(r@next), n + usize(1)); }},
}} }} }}
"""
FIND = f"""fn find(head: Option<ptr<L>>, {STABLE}, k: u8) -> Option<ptr<L>> {{
loop (cur = head, n = usize(0)) {{ match cur {{
None => {{ return {NONE}; }},
Some(p) => {{ assert(n < usize(9)); {R} if (read(r@k) == k) {{ return Option<ptr<L>>::Some(p); }}
else {{ continue(read(r@next), n + usize(1)); }} }},
}} }} }}
"""
LAST = f"""fn last(h: ptr<L>, {STABLE}) -> u8 {{
loop (p = h, n = usize(0)) {{ assert(n < usize(9)); {R}
match read(r@next) {{ None => {{ break read(r@k); }}, Some(q) => {{ continue(q, n + usize(1)); }}, }} }} }}
"""
END = KEY + f"""fn end(h: ptr<L>, {STABLE}) -> ptr<L> {{
loop (p = h) {{ {R}match read(r@next) {{ None => {{ break p; }}, Some(q) => {{ continue(q); }}, }} }} }}
"""
TIMES = KEY + f"""fn times(p: ptr<L>, {STABLE}, m: u8) -> u8 {{
loop (i = u8(0), t = u8(0)) {{ if (i < m) {{ continue(i + u8(1), key(p, s)); }} else {{ break t; }} }} }}
"""
FIELD = "fn of(x: ref<read,u8>) -> u8 { read(x) }\n"
WHOLE = "fn all(q: ref<read,L>) -> u8 { read(q@k) }\n"
BACK = "fn back(q: ref<read,L>) -> ptr<L> { ptr_from_ref(q) }\n"
WRITE = "let w = ref_from_ptr(write, a, s); store(w@k, u8(9)); "
MEET = ("fn put(w: ref<write,u8>, r: ref<read,u8>) -> u8 { let i = read(r); if (i < u8(2)) { store(w, u8(9)); "
        "u8(1) - read(r) } else { u8(0) } }\n")
SPOIL = "if (i < u8(2)) { " + WRITE + "let j = u8(1) - %s; unit } else { unit };"

# The number of `unchecked` that the C names, and of calls that rely on them: the two calls of work are among these, and
# a call that is proved, such as mid(b, s) in one_of_two_calls, is not.
RIGHT = {
    "direct": (1, 2, program("", P + gives(R + "read(r@k)", "if (n < usize(2)) { u8(1) } else { u8(2) }"), two=True)),
    "known": (0, 0, program(KEY, gives("key(b, s)", "u8(2)"))),
    "either": (0, 0, program(KEY, P + gives("key(p, s)", "if (n < usize(2)) { u8(1) } else { u8(2) }"))),
    "read_link": (0, 0, program(KEY, gives("let r = ref_from_ptr(read, b, s); match read(r@next) { None => { u8(0) }, "
                                           "Some(q) => { key(q, s) }, }", "u8(1)"))),
    "found": (2, 5, program(FIND, gives("match find(Option<ptr<L>>::Some(b), s, u8(1)) { None => { u8(0) }, "
                                        "Some(p) => { " + R + "read(r@k) }, }", "u8(1)"))),
    "not_found": (1, 3, program(FIND, gives("match find(Option<ptr<L>>::Some(b), s, u8(7)) { None => { u8(0) }, "
                                            "Some(p) => { u8(1) }, }", "u8(0)"))),
    "count": (1, 3, program(COUNT, gives("count(Option<ptr<L>>::Some(b), s)", "usize(2)"))),
    "count_none": (1, 3, program(COUNT, gives(f"count({NONE}, s)", "usize(0)"))),
    "last": (1, 3, program(LAST, gives("last(b, s)", "u8(1)"))),
    "end": (2, 6, program(END, gives("key(end(b, s), s)", "u8(1)"))),
    "same_pointer": (0, 0, program(KEY, "let p = loop (c = b, i = u8(0)) { if (i < u8(3)) { continue(c, i + u8(1)); } "
                                   "else { break b; } }; " + gives("key(p, s)", "u8(2)"))),
    "times": (0, 0, program(TIMES, gives("times(b, s, u8(3))", "u8(2)"))),
    "one_of_two_calls": (2, 6, program(MID, "let m = loan_read(d) { |s| mid(b, s) }; assert(m == u8(2)); " +
                                       each("mid(q, s);"))),
    "two_in_one": (2, 4, program("", P + gives(R + "let r2 = unchecked ref_from_ptr(read, p, s); let v = read(r2@k); "
                                               "read(r@k)", "if (n < usize(2)) { u8(1) } else { u8(2) }"), two=True)),
    "two_pointers": (0, 0, program(
        f"fn same(p: ptr<L>, q: ptr<L>, {STABLE}) -> bool {{ let r = unchecked ref_from_ptr(read, p, s); "
        "let t = unchecked ref_from_ptr(read, q, s); let i = read(r@k); let j = read(t@k); i == j }\n",
        P + lent("same(p, b, s)") + " if (x) { assert(n > usize(1)); } else { assert(n < usize(2)); };")),
    "field_lent": (1, 2, program(FIELD, each("let i = of(r@k); assert(i < u8(3));") + " assert(x == u8(2));")),
    "whole_lent": (1, 2, program(WHOLE, each("let i = all(r); let v = read(r); assert(v@k == i);"))),
    "write_beside": (1, 2, program("", each(WRITE + "let i = read(r@k); assert(i > u8(1));"))),
    "write_beside_call": (1, 2, program(
        "fn put(w: ref<write,u8>, q: ref<read,u8>) -> u8 { store(w, u8(9)); read(q) }\n",
        each("let w = ref_from_ptr(write, a, s); let i = put(w@k, r@k); assert(i > u8(1));"))),
    "loan_in_loop": (1, 2, program("", """let h0 = loan_read(d) { |s| let r = ref_from_ptr(read, b, s); read(r@next) };
let x = loop (c = h0, n = u8(0)) { match c { None => { break n; }, Some(p) => { if (n < u8(9)) {
let c2 = loan_read(d) { |s| """ + R + "read(r@next) }; continue(c2, n + u8(1)); } else { break n; } }, } }; "
                                   "assert(x == u8(1));")),
    "checked_in_loop": (0, 0, program(
        f"fn turns(p: ptr<L>, {STABLE}) -> u8 {{ loop (i = u8(0)) {{ let r = ref_from_ptr(read, p, s); "
        "if (i < read(r@k)) { continue(i + u8(1)); } else { break i; } } }\n", gives("turns(b, s)", "u8(2)"))),
}

# Calls that do not walk the body of a function that relies: those of a cycle, and those that a summary or an answer
# decides. Here every call of these functions relies on both promises, and no other call does.
MAIN = "fn main() -> unit { work(usize(1)); work(usize(3)); unit }"
CHAIN = program(KEY, each("let i = key(q, s);"))
LARGE = "".join(f"let a{i} = if (n < usize({i + 2})) {{ usize({i}) }} else {{ usize({i + 1}) }}; assert(a{i} <= usize({i + 1})); "
                for i in range(60))
FAR = {
    "levels": ("work once twice", "fn once(n: usize) -> unit { work(n); work(n) }\n"
               "fn twice(n: usize) -> unit { once(n); work(n); once(n) }\n"
               "fn main() -> unit { twice(usize(1)); once(usize(3)); twice(usize(3)); unit }"),
    "cycle": ("work turn via", "fn turn(n: usize) -> unit { if (n > usize(0)) { work(n); turn(n - usize(1)) } else { unit } }\n"
              "fn via(n: usize) -> unit { turn(n) }\nfn main() -> unit { turn(usize(2)); via(usize(1)); unit }"),
    "large": ("work large", "fn large(n: usize) -> unit { " + LARGE + "work(n) }\nfn plain(n: usize) -> unit { " + LARGE +
              "unit }\nfn main() -> unit { " + "".join(f"large(usize({i})); plain(usize({i})); " for i in range(6)) + "unit }"),
    "many": ("work " + " ".join(f"f{i}" for i in range(50)),
             "".join(f"fn f{i}(n: usize) -> unit {{ {'; '.join(['work(n)'] * 50)} }}\n" for i in range(50)) +
             "fn main() -> unit { " + "".join(f"if (usize(1) > usize(1)) {{ f{i}(usize(1)) }} else {{ unit }}; "
                                              for i in range(50)) + "unit }"),
}
assert CHAIN.count(MAIN) == 1
for far, (names, text) in FAR.items():
    text = CHAIN.replace(MAIN, text)
    calls = sum(len(re.findall(rf"(?<!fn )\b{name}\(", text)) for name in names.split())
    RIGHT[far] = (2, 2 * calls + 1, text)  # and the call of key, by its own promise only

# One arm proves its ref and the other one does not, or the first iteration does.
RIGHT["arm_beside"] = (1, 2, program("", P + gives(
    "if (n < usize(2)) { let r = ref_from_ptr(read, a, s); read(r@k) } else { " + R + "read(r@k) }",
    "if (n < usize(2)) { u8(1) } else { u8(2) }"), two=True))
RIGHT["first_proved"] = (1, 2, program("", each("let t = ref_from_ptr(read, b, s); let j = read(t@k); assert(j == u8(2));")))

STALE, OTHER = "P3-STALE-POINTER", "ALLOCATED-DOMAIN-MISMATCH"
HELD, PROMISE = "P3-REF-CONFLICT", "UNCHECKED-REF-USE"
TWO_CALLS = "let y = loan_read(%s) { |s| key(%s, s) }; let x = loan_read(%s) { |s| key(%s, s) };"
WRONG = {
    # A call, or the entry of a loop, knows that the promise is false.
    "ended": (STALE, program(KEY, lent("key(b, s)"), ended=True)),
    "ended_direct": (STALE, program("", lent("let r = unchecked ref_from_ptr(read, b, s); read(r@k)"), ended=True)),
    "ended_both": (STALE, program(KEY, "let p = if (n < usize(2)) { b } else { b }; " + lent("key(p, s)"), ended=True)),
    "ended_through": (STALE, program(MID, lent("mid(b, s)"), ended=True)),
    "ended_count": (STALE, program(COUNT, lent("count(Option<ptr<L>>::Some(b), s)"), ended=True)),
    "ended_last": (STALE, program(LAST, lent("last(b, s)"), ended=True)),
    "ended_times": (STALE, program(TIMES, lent("times(b, s, u8(3))"), ended=True)),
    "ended_after_good": (STALE, program(KEY, TWO_CALLS % ("d", "a", "d", "b"), ended=True)),
    "ended_before_good": (STALE, program(KEY, TWO_CALLS % ("d", "b", "d", "a"), ended=True)),
    "other": (OTHER, program(KEY, lent("key(b, s)"), two=True)),
    "other_count": (OTHER, program(COUNT, lent("count(Option<ptr<L>>::Some(b), s)"), two=True)),
    "other_after_good": (OTHER, program(KEY, TWO_CALLS % ("e", "b", "d", "b"), two=True)),
    "other_before_good": (OTHER, program(KEY, TWO_CALLS % ("d", "b", "e", "b"), two=True)),
    "ended_by_loop": (STALE, program("", "let p = loop (i = u8(0)) { if (i < u8(3)) { continue(i + u8(1)); } else { "
                                     "break b; } }; " + lent("let r = unchecked ref_from_ptr(read, p, s); read(r@k)"),
                                     ended=True)),
    # The promise gives no pointer.
    "back": (PROMISE, program(BACK, P + lent(R + "back(r)"), two=True)),
    "back_loop": (PROMISE, program(BACK, each("let z = back(r);"))),
    "same": (PROMISE, program(f"fn same(p: ptr<L>, {STABLE}) -> ptr<L> {{ {R} ptr_from_ref(r) }}\n",
                              P + lent("same(p, s)"), two=True)),
    "block": (PROMISE, program("", P + lent("let t = { " + R + "r }; let q = ptr_from_ref(t); read(t@k)"), two=True)),
    # Nor does it hold for the next operation.
    "then_checked": (OTHER, program(f"fn twice(p: ptr<L>, {STABLE}) -> u8 {{ {R} let t = ref_from_ptr(read, p, s); "
                                    "read(t@k) }\n", P + lent("twice(p, s)"), two=True)),
    "then_return": (OTHER, program(KEY, P + lent("let v = key(p, s); let t = ref_from_ptr(read, p, s); read(t@k)"),
                                   two=True)),
    "end_checked": ("P3-UNKNOWN-PROVENANCE", program(END, lent("let p = end(b, s); let t = ref_from_ptr(read, p, s); "
                                                               "read(t@k)"))),
    "end_written": ("P3-UNKNOWN-PROVENANCE", program(END, lent("let p = end(b, s); let w = ref_from_ptr(write, p, s); "
                                                               "store(w@k, u8(9))"))),
    "then_write": ("P7-SINGULAR-REF-PRECISION", program("", each("let w = ref_from_ptr(write, q, s); unit;"))),
    "then_destroy": (STALE, program(KEY, P + lent("key(p, s)") + free("p", "d"))),
    "destroy_beside": (HELD, program("", each("let z = loan_exclusive_read(d) { |z| destroy(q, z) };"))),
    "finalize_beside": (HELD, program("", P + lent(R + "finalize_domain(d); read(r@k)"))),
    "write_mode": ("UNCHECKED-READ-MODE", program(KEY.replace("read, p", "write, p"), lent("key(b, s)"))),
    "write_through": ("P3-TYPE-MISMATCH", program("", P + lent(R + "store(r@k, u8(2)); u8(1)"))),
    "escape": ("P8-EXIT-DEPENDENCY", program("", P + lent("unchecked ref_from_ptr(read, p, s)"))),
    # And no value: the write can have changed what was read, or ended the payload.
    "value": ("INTEGER-ARITHMETIC-PRECISION", program("", each("let i = read(r@k); " + SPOIL % "read(r@k)"))),
    "value_field": ("INTEGER-ARITHMETIC-PRECISION", program(FIELD, each("let i = of(r@k); " + SPOIL % "of(r@k)"))),
    "value_whole": ("INTEGER-ARITHMETIC-PRECISION", program(WHOLE, each("let i = all(r); " + SPOIL % "all(r)"))),
    "value_callee": ("INTEGER-ARITHMETIC-PRECISION", program(
        "fn put(w: ref<write,L>, r: ref<read,L>) -> u8 { let i = read(r@k); if (i < u8(2)) { store(w@k, u8(9)); "
        "u8(1) - read(r@k) } else { u8(0) } }\n", each("let w = ref_from_ptr(write, a, s); put(w, r);"))),
    # What the author vouches for can be what the other ref leads to, also where a call goes by a summary.
    "meet_joined": ("INTEGER-ARITHMETIC-RANGE", program(MEET, P + lent(R + WRITE + "store(w@k, u8(1)); put(w@k, r@k)"))),
    "meet_loop": ("INTEGER-ARITHMETIC-PRECISION", program(MEET, each(WRITE + "store(w@k, u8(1)); let i = put(w@k, r@k);"))),
    "meet_below": ("INTEGER-ARITHMETIC-PRECISION", program(
        MEET + "fn over(w: ref<write,u8>, r: ref<read,u8>) -> u8 { put(w, r) }\n"
        f"fn low(w: ref<write,u8>, p: ptr<L>, {STABLE}) -> u8 {{ {R} over(w, r@k) }}\n",
        P + lent(WRITE + "store(w@k, u8(1)); low(w@k, p, s)"))),
    "payload": ("ALLOCATED-CLOSED-WORLD-PRECISION", program("", each(
        "let w = ref_from_ptr(write, a, s); match r@next { None => { unit }, Some(v) => { "
        f"store(w@next, {NONE}); let z = read(v); unit }}, }};"))),
}
WARNING = re.compile(r"/\* unchecked (\d+):(\d+): (?:the author vouches for the target|the call at (\d+):(\d+) relies on it) \*/")


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, timeout=120)


def told(text, c):
    """The places that the C names, each of them read again in the program."""
    lines, promises, calls = text.split("\n"), 0, 0
    for found in WARNING.finditer(c):
        line, column, call_line, call_column = (int(g) if g else None for g in found.groups())
        assert lines[line - 1][column - 1:].startswith("unchecked "), found[0]
        if call_line:
            assert re.match(r"\w+\(", lines[call_line - 1][call_column - 1:]), found[0]
            calls += 1
        else:
            promises += 1
    return promises, calls


def right(name):
    promises, calls, text = RIGHT[name]
    with tempfile.TemporaryDirectory() as directory:
        nl, c, exe = (Path(directory) / f"a{end}" for end in (".nl", ".c", ""))
        nl.write_text(text)
        record = None
        for compiler in (newlangc, *others):
            done = run(compiler, str(nl))
            if done.returncode:
                break
            known = told(text, done.stdout)
            if known != (promises, calls):
                return f"{name}: the C names {known}, not {(promises, calls)}"
            found = WARNING.findall(done.stdout)
            if found != (record or found):
                return f"{name}: {compiler} names other calls"
            record = found
            c.write_text(done.stdout)
            done = run(cc, *FLAGS, str(c), "-o", str(exe))
            if not done.returncode:
                done = run(str(exe))
            if done.returncode:
                break
    return f"{name}: {done.returncode}: {done.stderr[:600]}" if done.returncode else None


def wrong(name):
    code, text = WRONG[name]
    with tempfile.TemporaryDirectory() as directory:
        nl = Path(directory) / "a.nl"
        nl.write_text(text)
        for compiler in (newlangc, *others):
            done = run(compiler, "--check", str(nl))
            if done.returncode != 3 or f"[{code}]" not in done.stderr:
                return f"{name}: {done.returncode}: {done.stderr[:300]}"


with ThreadPoolExecutor() as pool:
    failures = [*filter(None, pool.map(right, part(RIGHT))), *filter(None, pool.map(wrong, part(WRONG)))]
print(*failures, sep="\n")
print(f"{len(RIGHT)} programs run, {len(WRONG)} refused, {len(failures)} failures")
sys.exit(bool(failures))
