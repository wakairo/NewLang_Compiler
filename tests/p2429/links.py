"""A node can have any links and other fields, in any order and with any names. The same steps then have one meaning:
the native run gives the reads, requests and releases that an independent interpreter gives, with every request
failing in turn. A link that is left to a node that has ended can be copied and overwritten, but not followed."""

import os
from pathlib import Path
import random
import re
import runpy
import sys
from tempfile import TemporaryDirectory

from nodes import AROUND, OTHERS, Broken, Generator, Machine, Shape, Source, failures, random_shape, trace


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
SHOWN = 6  # requests that fail in one program
# One change each from a node with two links and a u8, then several at once.
SHAPES = {
    "base": (2, ["u8"], None),
    "first": (2, ["u8"], (2, 0, 1)),
    "between": (2, ["u8"], (0, 2, 1)),
    "u16": (2, ["u16"], None),
    "usize": (2, ["usize"], None),
    "bool": (2, ["bool"], None),
    "none": (2, [], None),
    "several": (2, ["u8", "u16", "usize", "bool"], None),
    "one-link": (1, ["u8"], None),
    "three-links": (3, ["u8"], None),
    "no-link": (0, ["u8", "u16"], None),
    "one-first": (1, ["u16", "bool"], (1, 0, 2)),
    "two-mixed": (2, ["usize", "u8", "u16"], (2, 1, 4, 0, 3)),
    "alone": (1, [], None),
    "four": (4, ["bool", "usize"], (4, 3, 0, 5, 2, 1)),
}
RENAMES = {"next": "forward", "prev": "payload", "payload": "next", "child": "value", "spare": "x", "value": "y",
           "live": "z", "left": "w", "Node": "Entry"}

NODE = "struct Node { v: u16, back: Option<ptr<Node>>, on: bool, next: Option<ptr<Node>> }\n"
LINK = "Option<ptr<Node>>"

# Older tests expected a refusal of these valid programs.
OLDER = {
    "p752/sources": ("order_h_t", "order_t_h", "two_original_hook", "negative_wrong_self", "negative_three_link",
                     "negative_two_h", "negative_reversed_h", "negative_two_t"),
    "p761/sources": ("limits_h_first", "tuning_t_first"),
    "p761/controls": ("foreign_h", "foreign_t", "uncalled"),
    "p1387/sources": ("N-profile-seven", "N-profile-eight", "N-profile-nine-reordered"),
}


def nodes(count, body, free=None, functions=""):
    """`count` nodes n of one Domain are alive in `body`, then the nodes of `free` end."""
    def end(k):
        return f"let e{k} = loan_exclusive_read(d) {{ |z| destroy(p{k}, z) }}; let r{k} = erase_slot<Node>(e{k}); " \
            f"deallocate(a{k}, r{k}); "

    text = body.replace("END", end(1)) + "".join(end(k) for k in (range(count) if free is None else free)) + \
        "finalize_domain(d); unit"
    for k in reversed(range(count)):
        text = f"match try_allocate_one<Node>() {{ None => {{ {''.join(end(j) for j in range(k))}" \
            f"{'finalize_domain(d);' if k else ''} unit }}, Some(g) => {{\n" \
            f"let OneBacking {{ allocation, raw }} = g; let a{k} = allocation; let s{k} = into_slot<Node>(raw); " \
            f"{'' if k else 'let d = lifetime_domain(); '}let p{k} = loan_read(d) {{ |s| initialize(s{k}, " \
            f"Node {{ v: u16({k + 1}00), back: {LINK}::None, on: true, next: {LINK}::None }}, s) }};\n{text} }}, }}"
    return f"{NODE}{functions}fn main() -> unit {{ {text} }}\n"


def store(node, link, field="next"):
    return f"loan_read(d) {{ |s| let w = ref_from_ptr(write, p{node}, s); store(w@{field}, {LINK}::{link}) }};\n"


READ = "let l = loan_read(d) { |s| let r = ref_from_ptr(read, p0, s); read(r@next) }; "
SOME = "Some(q) => { let v = loan_read(d) { |s| let r = ref_from_ptr(read, q, s); read(r@v) }; assert(v == WANT); " \
    "unit }, };\n"
FOLLOW = READ + "match l { None => { NONE unit }, " + SOME
TOLD = "let c = loan_read(d) { |s| let r = ref_from_ptr(read, p0, s); read(r@on) }; "
EITHER = TOLD + f"if (c) {{ {store(0, 'Some(p1)')} unit }} else {{ {store(0, 'None')} unit }};\n"
LOOP = "loop (i = usize(0)) { if (i < usize(2)) { BODY continue(i + usize(1)); } else { break unit; } };\n"
SETTER = f"fn set(n: ref<write, Node>, l: {LINK}) -> unit {{ store(n@next, l); unit }}\n"
NOT = "fn not(on: bool) -> bool { if (on) { false } else { true } }\n"
FIELD = f"fn clear(l: ref<write, {LINK}>) -> unit {{ store(l, {LINK}::None); unit }}\n"


def known(text, want="u16(1)", none=""):
    return text.replace("WANT", want).replace("NONE", none)


def accepted():
    """An arm that no execution enters asks nothing of the values in it."""
    reached = "assert(false);"
    yield "none", nodes(1, known(FOLLOW))
    yield "none-written", nodes(2, store(0, "Some(p1)") + store(0, "None") + "END" + known(FOLLOW), [0])
    yield "none-by-field", nodes(2, store(0, "Some(p1)") + "loan_read(d) { |s| let r = ref_from_ptr(write, p0, s); "
                                 "clear(r@next) };\n" + known(FOLLOW), None, FIELD)
    yield "none-on-both", nodes(2, TOLD + f"if (c) {{ {store(0, 'None')} unit }} else {{ {store(0, 'None')} unit }};"
                                + known(FOLLOW))
    yield "some-on-both", nodes(2, TOLD + f"if (c) {{ {store(0, 'Some(p1)')} unit }} else {{ {store(0, 'Some(p1)')} "
                                "unit };" + known(FOLLOW, "u16(200)", reached))
    yield "either-some", nodes(2, EITHER + known(FOLLOW, "u16(200)", reached))
    yield "either-none", nodes(2, EITHER.replace("if (c)", "if (not(c))") + known(FOLLOW), None, NOT)
    yield "none-in-loop", nodes(1, LOOP.replace("BODY", known(FOLLOW)))
    yield "none-chain", nodes(1, READ + "match l { None => { unit }, Some(q) => { loan_read(d) { |s| "
                              "let r = ref_from_ptr(write, q, s); match read(r@next) { None => { unit }, Some(z) => { "
                              f"let t = ref_from_ptr(write, z, s); store(t@back, {LINK}::Some(q)); "
                              "store(r@v, u16(3)); unit }, } }; unit }, };\n")
    yield "relinked", nodes(3, store(0, "Some(p1)") + "END" + store(0, "Some(p2)") +
                            known(FOLLOW, "u16(300)", reached), [2, 0])
    yield "stale-copied", nodes(3, store(0, "Some(p1)") + "END" + READ + "loan_read(d) { |s| "
                                "let w = ref_from_ptr(write, p2, s); store(w@back, l) };\n" + store(2, "None", "back") +
                                store(0, "None"), [2, 0])


def rejected():
    dead, stale, unknown = nodes_after_end(), "P3-STALE-POINTER", "P3-UNKNOWN-PROVENANCE"
    follow = known(FOLLOW)
    yield "ended", dead(store(0, "Some(p1)") + "END" + follow), stale
    yield "half-unlinked", dead(store(0, "Some(p1)") + store(1, "Some(p0)", "back") + store(1, "None", "back") +
                                "END" + follow), stale
    yield "some-after-none", dead(store(0, "None") + follow.replace("let l", "let k").replace("match l", "match k") +
                                  store(0, "Some(p1)") + "END" + follow), stale
    yield "some-by-link", dead(store(1, "Some(p0)", "back") + "let b = loan_read(d) { |s| let r = "
                               "ref_from_ptr(read, p1, s); read(r@back) }; match b { None => { unit }, Some(q) => { "
                               "loan_read(d) { |s| let r = ref_from_ptr(write, q, s); "
                               f"store(r@next, {LINK}::Some(p1)) }}; unit }}, }};\nEND" + follow), stale
    yield "some-by-call", nodes(2, "loan_read(d) { |s| let r = ref_from_ptr(write, p0, s); "
                                f"set(r, {LINK}::Some(p1)) }};\nEND" + follow, [0], SETTER), stale
    yield "either-ended", dead(EITHER + "END" + follow), stale
    # Only the first iteration has the None of the entry.
    yield "loop-field", dead("END" + LOOP.replace("BODY", follow + store(0, "Some(p1)"))), unknown
    yield "loop-value", dead(f"END loop (i = usize(0), l = {LINK}::None) {{ if (i < usize(2)) {{ match l {{ "
                             f"None => {{ unit }}, {known(SOME)} continue(i + usize(1), {LINK}::Some(p1)); }} "
                             "else { break unit; } };\n"), unknown
    yield "loop-after", dead("END" + LOOP.replace("BODY", store(0, "Some(p1)")) + follow), unknown
    # Types, names and duties of an arm do not depend on who enters it.
    yield "arm-type", nodes(1, follow.replace("let r =", "let t = u8(1) + u16(1); let r =")), "INTEGER-OPERAND-TYPE"
    yield "arm-name", nodes(1, follow.replace("r@v", "r@w")), "FIELD-UNKNOWN"
    yield "arm-leak", nodes(1, follow.replace("Some(q) => {", "Some(q) => { let k = lifetime_domain();")), \
        "P5-SCOPE-OBLIGATION"
    yield "arm-end", dead(follow.replace("Some(q) => {", "Some(q) => { END")), "P6-AVAILABILITY-JOIN"


def nodes_after_end():
    return lambda body: nodes(2, body, [0])


BROKEN = {
    "stale": ("stale", ("P3-STALE-POINTER", "P3-UNKNOWN-PROVENANCE")),
    "stale-ptr": ("stale", ("P3-STALE-POINTER", "P3-USE-AFTER-CONSUME")),
    "twice": ("stale", ("P3-STALE-POINTER", "P3-USE-AFTER-CONSUME")),
    "domain": ("domain", ("ALLOCATED-DOMAIN-MISMATCH",)),
    "early": ("early", ("P3-GOVERNED-ROOTS-LIVE",)),
    "leak": ("early", ("P3-GOVERNED-ROOTS-LIVE",)),
}


def breaks(steps):
    found = set()
    for _, _, fails in failures(7):
        for x in (0, 1):
            try:
                Machine(steps, x, fails)
            except Broken as reason:
                found.add(str(reason))
    return found


def renamed(text):
    return re.sub(r"\b(" + "|".join(RENAMES) + r")\b", lambda name: RENAMES[name[0]], text)


def main(compiler, host, sanitizer, part):
    with TemporaryDirectory(prefix="p2429-") as tmp:
        tmp = Path(tmp)

        def native(name, text, level):
            source, output, exe = tmp / f"{name}.nl", tmp / f"{name}.c", tmp / name
            source.write_text(text)
            output.write_bytes(SUPPORT["success"](compiler, source))
            flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
            SUPPORT["success"](host, *SUPPORT["STRICT"], *flags, level, "-Wl,--wrap=malloc,--wrap=free", output,
                               HERE / "trace.c", "-o", exe)
            return exe

        def compare(name, shape, steps, style, around=(), levels=("-O2",)):
            text = Source(shape, steps, style, OTHERS if around or style % 3 == 0 else "", around).text
            count = trace(steps, len(around))[1]
            chosen = {0, *random.Random(name).sample(range(1, count + 1), min(count, SHOWN))}
            for level in levels:
                exe = native(name, text, level)
                for k, later, fails in failures(count):
                    if k in chosen:
                        os.environ.update({"P2429_FAIL": str(k), "P2429_LATER": str(int(later))})
                        got = SUPPORT["success"](exe).decode().split()
                        want = trace(steps, len(around), fails)[0]
                        assert got == want, (name, k, later, got, want)
                exe.unlink()
            print(f"{name}: {shape.declaration().strip()} {count} requests", flush=True)
            return text

        def verdict(name, text):
            source = tmp / f"{name}.nl"
            source.write_text(text)
            result = SUPPORT["run"](compiler, "--check", source)
            code = re.search(rb"\[([A-Z0-9-]+)\]", result.stderr)
            assert (result.returncode, code) == (0, None) or (result.returncode == 3 and code), result
            return code and code[1].decode()

        def reject(name, text, codes):
            directory = tmp / f"{name}-outputs"
            directory.mkdir()
            code = verdict(name, text)
            assert code in codes, (name, code, codes)
            SUPPORT["reject"](compiler, tmp / f"{name}.nl", directory, code)
            print(f"{name}: {code}", flush=True)

        if part == "shapes":
            for number, (name, (links, others, order)) in enumerate(SHAPES.items()):
                shape = Shape(links, others, order)
                for count in (2, 3, 4):
                    steps = Generator(f"{name}-{count}", shape, count).steps
                    text = compare(f"{name}-{count}", shape, steps, number + count,
                                   levels=("-O0", "-O2") if count == 3 else ("-O2",))
                    for change, other in (("renamed", renamed(text)), ("others", OTHERS + text)):
                        assert OTHERS in text or verdict(f"{name}-{count}-{change}", other) is None
            return
        if part == "random":
            for seed in range(1000, 1040):
                compare(f"seed-{seed}", random_shape(seed), Generator(seed, random_shape(seed)).steps, seed,
                        [AROUND[seed % 4]] if seed % 5 < 2 else (), ("-O0",) if seed % 2 else ("-O2",))
            return
        older = [(name, (HERE.parent / directory / f"{name}.nl").read_text())
                 for directory, names in OLDER.items() for name in names]
        for name, text in (*accepted(), *older):
            exe, fail, events = native(name, text, "-O2"), 0, []
            while fail <= len(events):
                os.environ.update({"P2429_FAIL": str(fail), "P2429_LATER": "0"})
                run = SUPPORT["success"](exe).decode().split()
                assert sorted(e[1:] for e in run if e[0] == "A") == sorted(e[1:] for e in run if e[0] == "F"), name
                events = events or [e for e in run if e[0] == "A"]
                fail += 1
            print(f"{name}: {len(events)} requests", flush=True)
        for name, text, code in rejected():
            reject(name, text, (code,))
        # A name or a third link alone decided the answer here.
        for fields in ("next, prev, spare", "next, prev, child", "a, b, c", "next, prev", "next", "other"):
            links = "".join(f"{field}: {LINK}, " for field in fields.split(", "))
            for last in ("payload", "tag"):
                text = f"struct Node {{ {links}{last}: u8 }}\nfn main() -> unit {{ unit }}\n"
                assert verdict("declared", text) is None, text
        for bad, (reason, codes) in BROKEN.items():
            left = 8
            for seed in range(400):
                shape = random_shape(seed)
                program = Generator(seed, shape, bad=bad)
                if not program.broken or not left:
                    continue
                left -= 1
                assert reason in breaks(program.steps), (bad, seed)
                text = Source(shape, program.steps, None).text
                reject(f"{bad}-{seed}", text, codes)
                assert verdict("renamed", renamed(text)) in codes
            assert not left, bad


if __name__ == "__main__":
    main(*sys.argv[1:])
