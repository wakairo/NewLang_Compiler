"""One rule joins the arms of an IF, a value MATCH, a borrowed MATCH and an
allocation MATCH."""

from pathlib import Path
import re
import resource
import runpy
import sys
from concurrent.futures import ThreadPoolExecutor
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACE = runpy.run_path(str(HERE.parent / "p2421" / "run.py"))["TRACE"]

TYPES = """sum Two { A, B }
sum Three { C, D, E }
sum Level { Empty, Full(u8) }
struct Pair { left: u8, right: u8 }
"""
SPLIT = "let OneBacking { allocation, raw } = grant; "
RELEASE = "deallocate(allocation, raw); "
CLOSE = ("let taken = loan_exclusive_read(life) { |z| destroy(cell, z) }; "
         "let back = erase_slot<u8>(taken); finalize_domain(life); deallocate(allocation, back); ")


def grant(present, missing="u8(0)"):
    return f"match try_allocate_one<u8>() {{ None => {{ {missing} }}, Some(grant) => {{ {present} }}, }}"


def typed(present):
    return grant(SPLIT + "let slot = into_slot<u8>(raw); let life = lifetime_domain(); "
                 "let cell = loan_read(life) { |s| initialize(slot, u8(2), s) }; " + present)


def count(body):
    return f"loop (i = u8(0)) {{ if (i < u8(3)) {{ {body} }} else {{ break i; }} }}"


def heap_store(value):
    return f"loan_read(life) {{ |s| store(ref_from_ptr(write, cell, s), u8({value})) }}; unit"


def local_store(value):
    return f"loan_write(held) {{ |w| store(w, {value}) }}; unit"


SCALAR = ("target: ref<write,u8>", "u8(1)", "outside")
PAIR = ("target: ref<write,Pair>", "Pair { left: u8(1), right: u8(2) }", "outside@right")
LEVEL = ("target: ref<write,Level>", "Level::Full(u8(1))",
         "match outside { Empty => { u8(0) }, Full(v) => { v } }")
# name: caller's root, body with the choice at @, arms, result and root after each arm
JOINS = {
    "release-in-each-arm": (None, grant(SPLIT + "@"),
        [RELEASE + "u8(1)", RELEASE + "u8(2)", RELEASE + "u8(3)"], [1, 2, 3], None),
    "release-whole-grant": (None, grant("@"),
        [SPLIT + RELEASE + f"u8({i})" for i in (1, 2, 3)], [1, 2, 3], None),
    "release-through-moves": (None, grant(SPLIT + "let seen = @; seen"),
        ["let moved = allocation; deallocate(moved, raw); u8(1)",
         "let moved = raw; deallocate(allocation, moved); u8(2)", RELEASE + "u8(3)"], [1, 2, 3], None),
    "close-typed-object": (None, typed("@; u8(4)"), [CLOSE + "unit"] * 3, [4, 4, 4], None),
    "release-then-return": (None, grant(SPLIT + "let seen = @; seen"),
        [RELEASE + "return u8(1);", RELEASE + "u8(2)", RELEASE + "return u8(3);"], [1, 2, 3], None),
    "return-or-keep": (None, grant(SPLIT + "let seen = @; " + RELEASE + "seen"),
        [RELEASE + "return u8(1);", "u8(2)", "u8(3)"], [1, 2, 3], None),
    "every-arm-returns": (None, grant(SPLIT + "@"),
        [RELEASE + f"return u8({i});" for i in (1, 2, 3)], [1, 2, 3], None),
    "allocate-and-release": (None, grant(SPLIT + "let seen = @; seen"),
        [RELEASE + "let inner = " + grant(SPLIT + RELEASE + "u8(1)") + "; inner",
         RELEASE + "u8(2)", RELEASE + "u8(3)"], [1, 2, 3], None),
    "typed-object-changed": (None, typed(
        "@; let seen = loan_read(life) { |s| read(ref_from_ptr(read, cell, s)) }; " + CLOSE + "seen"),
        [heap_store(7), "unit", heap_store(9)], [7, 2, 9], None),
    "return-before-a-caller-write": (SCALAR, "let seen = " + grant(SPLIT + "let kept = @; kept") +
        "; store(target, u8(6)); seen",
        [RELEASE + "return u8(1);", RELEASE + "u8(2)", RELEASE + "return u8(3);"], [1, 2, 3], [1, 6, 1]),
    "payload-in-one-arm": (LEVEL,
        "match target { Empty => { u8(0) }, Full(held) => { @; read(held) } }",
        ["store(held, u8(5)); unit", "unit", "unit"], [5, 1, 1], [5, 1, 1]),
    "payload-every-arm-returns": (LEVEL,
        "match target { Empty => { u8(0) }, Full(held) => { @ } }",
        ["store(held, u8(5)); return u8(1);", "return read(held);", "return u8(3);"],
        [1, 1, 3], [5, 1, 1]),
    "payload-arm-changes-a-local": (LEVEL,
        "let kept = u8(1); match target { Empty => { unit }, Full(held) => { "
        "loan_write(kept) { |w| store(w, u8(6)) }; @ } }; kept",
        ["return kept;", "loan_write(kept) { |w| store(w, u8(7)) }; return kept;", "return u8(3);"],
        [6, 7, 3], [1, 1, 1]),
    "every-arm-returns-past-a-local": (LEVEL,
        "let kept = u8(2); let lead = Two::B; match lead { A => { unit }, B => { let held = kept; "
        "match target { Empty => { return u8(3); }, Full(value) => { @ } } } }; kept",
        ["return u8(4);", "return held;", "return read(value);"], [4, 2, 1], [1, 1, 1]),
    "inner-choice-returns-a-changed-local": (None,
        "let kept = u8(1); let seen = @; seen",
        ["u8(8)", "loan_write(kept) { |w| store(w, u8(6)) }; if (first) { return u8(2); } else { return kept; }",
         "u8(9)"], [8, 6, 9], None),
    "one-arm-writes": (SCALAR, "@; read(target)",
        ["store(target, u8(5)); unit", "unit", "unit"], [5, 1, 1], [5, 1, 1]),
    "arms-write-and-answer": (SCALAR, "let seen = @; seen",
        ["store(target, u8(5)); u8(7)", "u8(8)", "store(target, u8(6)); u8(9)"], [7, 8, 9], [5, 1, 6]),
    "field-in-one-arm": (PAIR, "@; let seen = read(target); seen@left",
        ["store(target@left, u8(5)); unit", "unit", "unit"], [5, 1, 1], [2, 2, 2]),
    "different-fields": (PAIR, "@; let seen = read(target); seen@left",
        ["store(target@left, u8(5)); unit", "store(target@right, u8(6)); unit", "unit"],
        [5, 1, 1], [2, 6, 2]),
    "whole-struct": (PAIR, "@; let seen = read(target); seen@left",
        ["store(target, Pair { left: u8(5), right: u8(6) }); unit", "unit", "unit"],
        [5, 1, 1], [6, 2, 2]),
    "whole-sum": (LEVEL, "@; match target { Empty => { u8(0) }, Full(v) => { read(v) } }",
        ["store(target, Level::Full(u8(5))); unit", "store(target, Level::Empty); unit", "unit"],
        [5, 0, 1], [5, 0, 1]),
    "local-changed-while-releasing": (None, grant(SPLIT + "let held = u8(1); @; held"),
        [local_store("u8(5)") .replace("unit", RELEASE + "unit"), RELEASE + "unit", RELEASE + "unit"],
        [5, 1, 1], None),
    "loop-exits": (None, count("@"),
        ["return u8(9);", "continue(i + u8(1));", "break u8(7);"], [9, 3, 7], None),
    "loop-local": (None, count(
        "let held = u8(1); @; if (held == u8(5)) { break held; } else { continue(i + u8(1)); }"),
        [local_store("u8(5)"), "unit", "unit"], [5, 3, 3], None),
}
# The two arms of an allocation join by the same rule. Each outcome is the
# answer and the root when no trial fails, then when trial 1 or 2 fails.
FREE_OTHER = "{ let OneBacking { allocation, raw } = other; deallocate(allocation, raw); unit }; "


def second_grant(present, missing):
    return grant(present, missing).replace("Some(grant)", "Some(other)")


ALLOCATING = {
    "one-arm-writes": (SCALAR, grant(SPLIT + "store(target, u8(5)); " + RELEASE + "u8(4)"),
        [(4, 5), (0, 1)]),
    "failure-writes": (SCALAR, grant(SPLIT + RELEASE + "u8(4)", "store(target, u8(5)); u8(0)"),
        [(4, 1), (0, 5)]),
    "both-write": (SCALAR, grant(SPLIT + RELEASE + "store(target, u8(5)); unit",
                                 "store(target, u8(6)); unit") + "; read(target)", [(5, 5), (6, 6)]),
    "return-after-a-write": (SCALAR, "let seen = " + grant(
        SPLIT + RELEASE + "store(target, u8(5)); return u8(4);", "u8(3)") + "; seen", [(4, 5), (3, 1)]),
    "failure-returns": (SCALAR, grant(SPLIT + RELEASE + "store(target, u8(5)); unit", "return u8(3);") +
        "; read(target)", [(5, 5), (3, 1)]),
    "field": (PAIR, grant(SPLIT + RELEASE + "store(target@right, u8(5)); u8(4)"), [(4, 5), (0, 2)]),
    "whole-struct": (PAIR, grant(SPLIT + RELEASE + "store(target, Pair { left: u8(6), right: u8(5) }); u8(4)"),
        [(4, 5), (0, 2)]),
    "whole-sum": (LEVEL, grant(SPLIT + RELEASE + "store(target, Level::Empty); u8(4)"), [(4, 0), (0, 1)]),
    "local": (None, "let held = u8(1); " + grant(SPLIT + RELEASE + local_store("u8(5)"), "unit") + "; held",
        [(5, None), (1, None)]),
    "return-after-local-changes": (SCALAR, "let held = u8(1); let whole = Pair { left: u8(1), right: u8(2) }; "
        "let level = Level::Full(u8(1)); " + grant(SPLIT + local_store("u8(5)") +
        "; loan_write(whole) { |w| store(w@right, u8(6)) }; loan_write(level) { |w| store(w, Level::Empty) }; " +
        RELEASE + "return held;", "unit") + "; let seen = match level { Empty => { u8(0) }, Full(v) => { v } }; seen",
        [(5, 1), (1, 1)]),
    "second-trial-writes": (SCALAR, grant("let seen = " + second_grant(
        FREE_OTHER + "store(target, u8(5)); u8(4)", "u8(3)") + "; " + SPLIT + RELEASE + "seen"),
        [(4, 5), (0, 1), (3, 1)]),
    "second-trial-releases-the-first": (SCALAR, grant("let seen = " + second_grant(
        FREE_OTHER + SPLIT + RELEASE + "u8(4)", SPLIT + RELEASE + "u8(3)") + "; store(target, seen); seen"),
        [(4, 4), (0, 1), (3, 3)]),
}
OWED, UNEVEN = "P5-SCOPE-OBLIGATION", "P6-AVAILABILITY-JOIN"
REJECTED = {
    "one-arm-keeps-it": (grant(SPLIT + "@"), [RELEASE + "u8(1)", "u8(2)", RELEASE + "u8(3)"], UNEVEN),
    "one-arm-keeps-the-grant": (grant("@"),
        [SPLIT + RELEASE + "u8(1)", "u8(2)", SPLIT + RELEASE + "u8(3)"], UNEVEN),
    "one-arm-keeps-the-object": (typed("@"), [CLOSE + "u8(1)", "u8(2)", CLOSE + "u8(3)"], UNEVEN),
    "one-arm-keeps-the-lifetime": (typed("@"),
        [CLOSE + "u8(1)", CLOSE.replace("finalize_domain(life); ", "") + "u8(2)", CLOSE + "u8(3)"], UNEVEN),
    "last-release-after-one-arm": (grant(SPLIT + "let seen = @; " + RELEASE + "seen"),
        [RELEASE + "u8(1)", "u8(2)", "u8(3)"], UNEVEN),
    "every-arm-keeps-it": (grant(SPLIT + "@"), ["u8(1)", "u8(2)", "u8(3)"], OWED),
    "arm-local-keeps-it": (grant(SPLIT + "@"),
        [RELEASE + "u8(1)", "let moved = raw; u8(2)", RELEASE + "u8(3)"], OWED),
    "return-keeps-it": (grant(SPLIT + "@"), ["return u8(1);", RELEASE + "u8(2)", RELEASE + "u8(3)"], OWED),
    "released-twice": (grant(SPLIT + "let seen = @; " + RELEASE + "seen"),
        [RELEASE + f"u8({i})" for i in (1, 2, 3)], "P3-USE-AFTER-CONSUME"),
}
# The same rejections when the choice is an allocation.
KEPT = {
    "trial-keeps-it": (grant(SPLIT + "store(target, u8(5)); u8(4)"), OWED),
    "trial-return-keeps-it": ("let seen = " + grant(SPLIT + "return u8(4);") + "; seen", OWED),
    "second-trial-uneven": (grant("let seen = " + second_grant(
        FREE_OTHER + SPLIT + RELEASE + "u8(4)", "u8(3)") + "; seen"), UNEVEN),
    "trial-write-forgets": (grant(SPLIT + RELEASE + "store(target, u8(250)); unit", "unit") +
        "; let held = read(target); held + u8(10)", "INTEGER-ARITHMETIC-PRECISION"),
}
# The value after a join is known only as far as every edge agrees on it. A
# known tag leaves one edge, whose result is then out of range.
ROOM = "let more = held + u8(10); more"
FORGOTTEN = {
    "scalar": ("let held = u8(5); @; " + ROOM, local_store("u8(250)")),
    "field": ("let whole = Pair { left: u8(5), right: u8(1) }; @; let held = whole@left; " + ROOM,
              "loan_write(whole) { |w| store(w, Pair { left: u8(250), right: u8(1) }) }; unit"),
    "sum": ("let level = Level::Full(u8(5)); @; match level { Empty => { u8(0) }, Full(held) => { " + ROOM + " } }",
            "loan_write(level) { |w| store(w, Level::Full(u8(250))) }; unit"),
}
FORMS = ("if", "value-match", "borrowed-match")


def choice(form, arms):
    if form == "if":
        tail = f"{{ {arms[1]} }}" if len(arms) == 2 else f"{{ if (second) {{ {arms[1]} }} else {{ {arms[2]} }} }}"
        return f"if (first) {{ {arms[0]} }} else {tail}"
    names = "AB" if len(arms) == 2 else "CDE"
    return "match side { " + " ".join(f"{name} => {{ {arm} }}," for name, arm in zip(names, arms)) + " }"


def program(form, body, arms, root=None, results=None, after=None):
    kind, names = ("Two", "AB") if len(arms) == 2 else ("Three", "CDE")
    borrowed = form == "borrowed-match"
    side = f"ref<read,{kind}>" if borrowed else kind
    parameters = [*([root[0]] if root else []), "first: bool", "second: bool", f"side: {side}"]
    text = TYPES + f"fn run({', '.join(parameters)}) -> u8 {{\n    {body.replace('@', choice(form, arms), 1)}\n}}\n"
    text += "fn main() -> unit {\n"
    for i, name in enumerate(names):
        call = f"run({'w, ' if root else ''}{str(i == 0).lower()}, {str(i == 1).lower()}, " \
               f"{'s' if borrowed else f'{kind}::{name}'})"
        if borrowed:
            text += f"    let side{i} = {kind}::{name};\n"
            call = f"loan_read(side{i}) {{ |s| {call} }}"
        if root:
            text += f"    let outside{i} = {root[1]};\n"
            call = f"loan_write(outside{i}) {{ |w| {call} }}"
        text += f"    let result{i} = {call};\n"
        if results:
            text += f"    assert(result{i} == u8({results[i]}));\n"
        if after:
            seen = re.sub(r"\boutside\b", f"outside{i}", root[2])
            text += f"    let after{i} = {seen};\n    assert(after{i} == u8({after[i]}));\n"
    return text + "    unit\n}\n"


def calling(body, root, result=None, after=None):
    text = TYPES + f"fn run({root[0] if root else ''}) -> u8 {{\n    {body}\n}}\nfn main() -> unit {{\n"
    if root:
        text += f"    let outside = {root[1]};\n    let result = loan_write(outside) {{ |w| run(w) }};\n"
    else:
        text += "    let result = run();\n"
    if result is not None:
        text += f"    assert(result == u8({result}));\n"
    if after is not None:
        text += f"    let after = {root[2]};\n    assert(after == u8({after}));\n"
    return text + "    unit\n}\n"


def traced(compiler, host, source, directory, failed):
    """Run with the given allocation trial failing, and check every release."""
    success, run = SUPPORT["success"], SUPPORT["run"]
    code = success(compiler, source).decode()
    assert code.count("int main(void)") == 1
    code = f"#define FAILED {failed}\n" + TRACE + code.replace(
        "int main(void)", "int checked_main(void)") + \
        "int main(void)\n{\n    if (atexit(check_released)) return 8;\n    return checked_main();\n}\n"
    (directory / "traced.c").write_text(code)
    success(host, *SUPPORT["STRICT"], directory / "traced.c", "-o", directory / "traced")
    result = run(directory / "traced")
    return result.returncode, result.stderr


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2422-join-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = directory.with_suffix(".nl")
            source.write_text(text)
            return source, directory

        def accepted(item):
            (name, (root, body, arms, results, after)), size = item
            traces = []
            for form in FORMS:
                text = program(form, body, arms[:size], root, results, after)
                source, directory = case(f"{name}-{size}-{form}", text)
                SUPPORT["native"](compiler, host, sanitizer, source, directory)
                if "try_allocate_one" in body:
                    traces.append([traced(compiler, host, source, directory, failed) for failed in range(3)])
            assert all(item == traces[0] for item in traces), (name, traces)
            assert not traces or traces[0][0][0] == 0, (name, traces)
            return f"{name}: {size} arms agree in every form"

        def forgotten(item):
            (name, (body, change)), size = item
            for form in FORMS:
                text = program(form, body, ["unit", change, "unit"][:size])
                source, directory = case(f"{name}-{size}-{form}", text)
                SUPPORT["reject"](compiler, source, directory, "INTEGER-ARITHMETIC-PRECISION")

        def rejected(item):
            (name, (body, arms, code)), size = item
            for form in FORMS:
                source, directory = case(f"{name}-{size}-{form}", program(form, body, arms[:size]))
                SUPPORT["reject"](compiler, source, directory, code)

        def allocating(item):
            name, (root, body, outcomes) = item
            for failed, (result, after) in enumerate(outcomes):
                text = calling(body, root, result, after)
                source, directory = case(f"{name}-{failed}", text)
                if not failed:
                    SUPPORT["native"](compiler, host, sanitizer, source, directory)
                assert traced(compiler, host, source, directory, failed)[0] == 0, (name, failed)
            return f"{name}: every allocation outcome agrees"

        def kept(item):
            name, (body, code) = item
            source, directory = case(name, calling(body, SCALAR))
            SUPPORT["reject"](compiler, source, directory, code)

        with ThreadPoolExecutor(4) as pool:
            for line in pool.map(allocating, part(ALLOCATING.items())):
                print(line, flush=True)
            list(pool.map(kept, part(KEPT.items())))
            for line in pool.map(accepted, part((item, size) for item in JOINS.items() for size in (2, 3))):
                print(line, flush=True)
            list(pool.map(forgotten, part((item, size) for item in FORGOTTEN.items() for size in (2, 3))))
            list(pool.map(rejected, part((item, size) for item in REJECTED.items() for size in (2, 3))))

        for form in part(FORMS):
            text = program(form, grant(SPLIT + RELEASE + "@; u8(0)") + "; store(target, u8(5)); u8(0)",
                           ["return u8(1);", "unit"], ("target: ref<write,u8>", "u8(200)", "outside + u8(60)"),
                           after=[4, 4]).replace("let after0", "let result = outside0; let after0")
            source, directory = case(f"return-forgets-{form}", text)
            SUPPORT["reject"](compiler, source, directory, "INTEGER-ARITHMETIC-PRECISION")


if __name__ == "__main__":
    main(*sys.argv[1:])
