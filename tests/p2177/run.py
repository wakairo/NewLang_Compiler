"""Native observations for the ordinary checked IF edges.

The original Trial 8 files and their CHECK oracles are immutable. Instrument
the already emitted private C carriers and run the uninstrumented C too.
"""

from pathlib import Path
import re
import shlex
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402


TESTS = Path(__file__).resolve().parents[1]
R = TESTS / "r-trial8-check-if"
P = TESTS / "p2175"
SUPPORT = runpy.run_path(str(TESTS / "p1984" / "run.py"))
emit, invoke = SUPPORT["emit"], SUPPORT["invoke"]

# An explicit Return inside an IF has a different C path from a normal
# function epilogue. Observe it and the stores at the point of execution.
RETURN = re.compile(r"^( {8,})return(?: [^;\n]*)?;$", re.M)
CHANGE = re.compile(r"^( +)\*(nl_local_\d+) = (nl_incoming_\d+);$", re.M)
MAIN = re.compile(r"^int main\(void\)\n\{\n    nl_fn_(\d+)\(\);\n", re.M)
LOCAL = re.compile(r"^    (?:const )?\w+ (nl_local_\d+) = ", re.M)
CALL = re.compile(r"^    const \w+ (nl_call_\d+) = nl_fn_\d+\(", re.M)
MAIN_ITEM = re.compile(r"[{}]|\blet\s+(\w+)\s*=")


def main_bindings(source):
    source_main = source.split("fn main()", 1)[1]
    depth = 0
    for token in MAIN_ITEM.finditer(re.sub(r"//[^\n]*", "", source_main)):
        if token[0] == "{":
            depth += 1
        elif token[0] == "}":
            depth -= 1
            if depth == 0:
                return
        elif depth == 1:
            yield token[1]



def values(name, *parts):
    return {f"{name}.{member}": value for member, value in parts}


def product(name, *members):
    return values(name, *((f"f{i}", item) for i, item in enumerate(members)))


def port(first=12, second=79, final=88, sibling=95):
    return {
        "first": first, "after_first": 79, "preserved_first": sibling,
        "second": second, "after_second": final, "preserved_second": sibling,
    }


def mixed(first, second, third, fourth):
    return {
        "first": first, "second": second, "third": third, "fourth": fourth,
        "first_current": 127, "second_current": 179,
        "third_current": 211, "fourth_current": 223,
        "first_sibling": 19, "second_sibling": 23,
        "third_sibling": 29, "fourth_sibling": 31,
    }


def only_current():
    return {key: value for key, value in port().items()
            if key not in ("first", "second")}


R_CASES = (
    ("M01", "two-normal", 2, 0, {
        **values("left", ("f0.f0", 41), ("f0.f1.f0", 19), ("f0.f1.f1", 513),
                 ("f1.f0", 29), ("f1.f1", 701), ("f2", 109),
                 ("f3.f0", 19), ("f3.f1", 513)),
        **values("right", ("f0.f0", 53), ("f0.f1.f0", 19), ("f0.f1.f1", 513),
                 ("f1.f0", 31), ("f1.f1", 887), ("f2", 109),
                 ("f3.f0", 19), ("f3.f1", 513)),
    }),
    ("M02", "unilateral", 1, 0, {
        **product("@0", 16, 67, 91), **product("@1", 16, 16, 91),
    }),
    ("M03", "unchanged", 0, 0, {"@0": 23}),
    ("M04", "mixed-return", 4, 2, {
        "@0": 61, "@1": 47, **product("@2", 57, 17), **product("@3", 73, 94),
    }),
    ("M05", "all-return", 2, 2, {"@0": 79, "@1": 88}),
    ("M06", "nested", 2, 1, {"@0": 68, "@1": 38, "@2": 24}),
)

P_CASES = (
    ("M08", "two-updates", 2, 0, {
        **values("first", ("f0.f0", 51), ("f0.f1", 23), ("f1.f0", 281),
                 ("f1.f1", 89), ("f2", 67), ("f3", 31)),
        **values("second", ("f0.f0", 51), ("f0.f1", 23), ("f1.f0", 491),
                 ("f1.f1", 143), ("f2", 67), ("f3", 93)),
        **product("original", 51, 23),
    }),
    ("M09", "normal-three-fields", 2, 0, {**port(), "port.f2": 7}),
    ("M10", "two-normal-scalar-comparison", 1, 0, {
        **product("@0", 16, 67, 91), **product("@1", 16, 16, 91),
    }),
    ("M11", "two-normal-scalars", 1, 0, {
        **product("@0", 16, 67, 91), **product("@1", 16, 16, 91),
    }),
    ("M12", "normal-and-return", 4, 2, {
        **product("first", 107, 197, 131, 1),
        **product("second", 107, 277, 131, 0),
        **product("third", 107, 571, 131, 0),
        **product("fourth", 107, 631, 131, 2), "original": 107,
    }),
    ("M13", "mixed-caller-change", 4, 2, mixed(73, 73, 73, 73)),
    ("M14", "mixed-three-fields", 4, 2, {
        **mixed(73, 73, 73, 73),
        **{f"{name}_port.f2": 301 for name in ("first", "second", "third", "fourth")},
    }),
    ("M15", "mixed-unit", 2, 1, only_current()),
    ("M16", "mixed-distinct-types", 4, 2, mixed(73, 1, 73, 73)),
    ("M17", "mixed-unchanged-edges", 1, 0, {
        "result": 11, "first_current": 97, "second_current": 23,
        "first_sibling": 95, "second_sibling": 96,
    }),
    ("M18", "mixed-scalar-comparison", 2, 1, only_current()),
    ("M19", "mixed-scalar-families", 2, 1, {
        "first_result": 4, "second_result": 5,
        "current_first": 97, "current_second": 107, "first_sibling": 95, "second_sibling": 96,
    }),
    ("M20", "mixed-local-scalars", 0, 1, {"destination.f0": 62, "destination.f1": 211}),
    ("M21", "return-both-updates", 2, 2, {
        **product("first", 73, 127, 19), **product("second", 73, 179, 19), "original": 73,
    }),
    ("M22", "all-return-caller-change", 2, 2, port()),
    ("M23", "all-return-sequential-change", 4, 2, {
        "first": 127, "second": 179, "left_current": 129, "right_current": 181,
        "left_sibling": 19, "right_sibling": 23,
    }),
    ("M24", "all-return-mixed-sibling", 2, 2, port()),
    ("M25", "all-return-disjoint-roots", 1, 1, {
        "old": 12, "first_mode": 79, "second_mode": 34, "first_sibling": 95, "second_sibling": 96,
    }),
    ("M26", "all-return-three-fields", 2, 2, {**port(), "port.f2": 7}),
    ("M27", "all-return-one-field", 2, 2, {
        "first": 12, "second": 79, "after_first": 79, "after_second": 88,
    }),
    ("M28", "all-return-four-fields", 2, 2, {**port(), "id": 37, "port.f2": 7}),
    ("M29", "all-return-unchanged-arm", 1, 2, port(second=61, final=79)),
    ("M30", "all-return-three-targets", 2, 1, {
        "old": 12, "first_mode": 79, "second_mode": 34, "third_mode": 57,
        "first_sibling": 95, "second_sibling": 96, "third_port.f1": 97,
    }),
    ("M31", "all-return-two-children", 1, 1, {"old": 12, "first_mode": 79, "first_sibling": 95}),
    ("M32", "all-return-usize-field", 2, 2, {**port(second=279, final=288), "after_first": 279}),
    ("M33", "all-return-unit", 2, 2, only_current()),
    ("M34", "all-return-bool-field", 1, 1, {"old": 0, "current": 1, "sibling": 95, "port.f2": 7}),
    ("M35", "all-return-scalar-comparison", 2, 2, only_current()),
    ("M36", "all-return-scalars", 2, 2, {
        "first_result": 4, "second_result": 5,
        "current_first": 97, "current_second": 107, "first_sibling": 95, "second_sibling": 96,
    }),
)


def instrument(code, source, changes, returns, expected, early=False, branch=None, store=None):
    text = code.decode()
    main = MAIN.search(text)
    assert main, text
    body = f"static void nl_fn_{main[1]}(void)\n{{\n"
    start = text.index(body) + len(body)
    finish = text.index("\n}\n", start)
    generated = text[start:finish]
    candidates = list(main_bindings(source))
    locals_found = LOCAL.findall(generated)
    assert len(candidates) == len(locals_found), (candidates, locals_found)
    loc = dict(zip(candidates, locals_found, strict=True))
    loc.update({f"@{i}": name for i, name in enumerate(CALL.findall(generated))})
    checks = []
    for name, value in expected.items():
        base, dot, suffix = name.partition(".")
        checks.append(f"    if ({loc[base]}{dot}{suffix} != {value}) abort();\n")
    if branch is not None:
        # Observe the selected empty arm too, where there is no result value.
        arms = list(re.finditer(r"^    (?:if \([^\n]+\)|\} else) \{\n", generated, re.M))
        assert len(arms) == 2
        for index, arm in reversed(list(enumerate(arms, 1))):
            offset = start + arm.end()
            text = text[:offset] + f"        selected_arm = {index};\n" + text[offset:]
        generated = text[start:text.index("\n}\n", start)]
        checks.append(f"    if (selected_arm != {branch}) abort();\n")
    if early:
        marker = "        return;"
        assert generated.count(marker) == 1
        checks = ["    " + check for check in checks]
        index = start + generated.index(marker)
    else:
        index = start + generated.rindex("    return;")
    text = text[:index] + "".join(checks) + text[index:]
    if store is None:
        text = CHANGE.sub(lambda x: x[1] + "++seen_changes;\n" + x[0], text)
    else:
        place, values = store
        root, field = place.split(".", 1)
        assert values

        def observe_store(match):
            indent, pointer, incoming = match.groups()
            alternatives = " || ".join(
                f"(seen_changes == {i} && *{pointer} == {old} && {incoming} == {new})"
                for i, (old, new) in enumerate(values)
            )
            return (f"{indent}if ({pointer} != &{loc[root]}.{field} || !({alternatives})) abort();\n"
                    f"{indent}++seen_changes;\n{match[0]}")

        finish = text.index("\n}\n", start)
        observed = CHANGE.sub(observe_store, text[start:finish])
        text = text[:start] + observed + text[finish:]
    text = RETURN.sub(lambda x: x[1] + "++seen_exits;\n" + x[0], text)
    entry = MAIN.search(text)
    text = (text[:entry.end()]
            + f"    if (seen_changes != {changes} || seen_exits != {returns}) abort();\n"
            + text[entry.end():])
    return ("#include <stdlib.h>\nstatic unsigned seen_changes, seen_exits;\n"
            + ("static unsigned selected_arm;\n" if branch is not None else "")
            + text).encode()


def native(folder, host, sanitizer, code, mode, expected=b""):
    src = folder / f"{mode}.c"
    src.write_bytes(code)
    flags = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    if sanitizer == "address":
        flags += ["-fno-pie", "-no-pie"]
    for opt in ("-O0", "-O2"):
        dest = folder / f"{mode}{opt}"
        subprocess.run([host, *flags, opt, src, "-o", dest], check=True, timeout=60)
        run = subprocess.run([dest], capture_output=True, timeout=30)
        assert run.returncode == 0 and run.stdout == expected and not run.stderr, (
            src, opt, run.returncode, run.stdout, run.stderr
        )


def positive(folder, compiler, host, sanitizer, source, changes, returns, expected,
             early=False, branch=None, store=None):
    folder.mkdir()
    code = emit(compiler, folder, source, True)
    native(folder, host, sanitizer, code, "plain")
    native(folder, host, sanitizer,
           instrument(code, source, changes, returns, expected, early, branch, store), "observed")


def legacy(folder, compiler, host, sanitizer):
    folder.mkdir()
    text = (R / "older-field.nl").read_text()
    code = emit(compiler, folder, text, True)
    native(folder, host, sanitizer, code, "plain")
    fields = re.findall(rb"^    const uint8_t (nl_local_\d+) = nl_local_\d+\.f[01];$", code, re.M)
    assert len(fields) == 2
    observation = (b'    printf("%u,%u\\n", (unsigned)' + fields[0]
                   + b", (unsigned)" + fields[1] + b");\n")
    end = runpy.run_path(str(TESTS / "support/c17_native_observation.py"))["unit_exit"](code)
    instrumented = b"#include <stdio.h>\n" + code[:end] + observation + code[end:]
    native(folder, host, sanitizer, instrumented, "observed", b"71,13\n")


def input_for(field_type, count, placement, spelling):
    aliases = ("rate", "value", "mode")
    field_name = aliases[spelling]
    if field_type == "bool":
        definitions = ("    let initial = usize(4) < usize(1);\n"
                       "    let incoming = usize(1) < usize(4);\n")
    else:
        first, second = (12, 67) if field_type == "u8" else (513, 701)
        definitions = f"    let initial = {field_type}({first});\n    let incoming = {field_type}({second});\n"
    extras = [("marker", "u8", "u8(91)"), ("serial", "usize", "usize(307)"),
              ("tag", "u8", "u8(37)")][:count - 1]
    fields = [(field_name, field_type, "initial"), *extras]
    if spelling == 1 and count >= 2:
        fields = [*extras, fields[0]]
    decl = ", ".join(f"{name}: {kind}" for name, kind, _ in fields)
    order = list(reversed(fields)) if spelling == 2 else fields
    init = ", ".join(f"{name}: {val}" for name, _, val in order)
    result_decl = ", ".join([f"previous: {field_type}", f"current: {field_type}",
                             *(f"{name}: {kind}" for name, kind, _ in extras)])
    result_init = ", ".join(["previous: displaced", f"current: dial@{field_name}",
                             *(f"{name}: dial@{name}" for name, _, _ in extras)])
    decoration = "usize(1) < usize(4);"
    helper = "\n".join([
        "fn sample(choose: bool) -> Sample {", definitions.rstrip(),
        f"    let dial = Dial {{ {init} }};",
        "    let displaced = if (choose) {",
        *([f"        {decoration}"] if placement == 1 else []),
        f"        loan_write(dial@{field_name}) {{ |slot|",
        *([f"            {decoration}"] if placement == 2 else []),
        "            replace(slot, incoming)",
        "        }",
        "    } else {",
        f"        dial@{field_name}",
        "    };",
        f"    Sample {{ {result_init} }}",
        "}",
    ])
    decls = f"struct Dial {{ {decl} }}\nstruct Sample {{ {result_decl} }}"
    groups = [helper, decls] if spelling == 2 else [decls, helper]
    groups.append("""fn main() -> unit {
    let yes = usize(1) < usize(4);
    let no = usize(4) < usize(1);
    let changed = sample(yes);
    let kept = sample(no);
    changed;
    kept;
    unit
}""")
    return "\n\n".join(groups) + "\n"


def generated_pairwise():
    types = ("u8", "usize", "bool")
    declared = (1, 2, 4)
    incoming = ((12, 67), (513, 701), (0, 1))
    for i, kind in enumerate(types):
        for j, fields in enumerate(declared):
            text = input_for(kind, fields, (i+j) % 3, (i+2*j) % 3)
            original, updated = incoming[i]
            siblings = (91, 307, 37)[:fields-1]
            expected = {
                **product("changed", original, updated, *siblings),
                **product("kept", original, original, *siblings),
            }
            yield f"M{39 + 3*i + j}", text, 1, 0, expected


def observer(root, compiler, host, sanitizer):
    scratch = root / "r8"
    scratch.mkdir()
    flags = []
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    if sanitizer == "address":
        flags += ["-fno-pie", "-no-pie"]
    driver = root / "observer-cc"
    driver.write_text("#!/bin/sh\nexec " + shlex.join([host, *flags]) + ' "$@"\n')
    driver.chmod(0o700)
    subprocess.run([sys.executable, "-B", R / "run.py",
                    "--compiler", compiler, "--include", TESTS.parent / "include",
                    "--libraries", compiler.parent, "--cc", driver,
                    "--scratch", scratch], check=True, timeout=120)


def perturbations():
    cases = {item[0]: ((group / (item[1] + ".nl")).read_text(), *item[2:])
             for group, entries in ((R, R_CASES), (P, P_CASES)) for item in entries}

    def changed(case, transform):
        source, writes, exits, expected = cases[case]
        variant = transform(source)
        assert variant != source
        return variant, writes, exits, expected

    yield "rename-fields", changed(
        "M02", lambda text: re.sub(r"\brate\b", "capacity", text))
    yield "move-function", changed(
        "M06", lambda text: text[text.index("fn main()"):] + "\n" + text[:text.index("fn main()")])
    yield "initializer-order", changed(
        "M02", lambda text: text.replace("trace: u8(91), rate: u8(16)",
                                       "rate: u8(16), trace: u8(91)"))
    yield "comment-crlf", changed(
        "M01", lambda text: text.replace("} else {", "} // chosen edge\nelse {")
                               .replace("\n", "\r\n"))
    yield "ordinary-statement", changed(
        "M04", lambda text: text.replace("} else {", "} else {\n    usize(1) < usize(4);"))
    source, writes, exits, expected = cases["M05"]
    tail = source.replace("return lever@state;", "lever@state")
    assert tail != source
    yield "returns-to-tails", (tail, writes, 0, expected)
    source, writes, exits, expected = cases["M15"]
    assert "return unit;" in source
    yield "unit-tail-equivalent", (source.replace("return unit;", "unit"),
                                    writes, exits - 1, expected)
    source, _, _, _ = cases["M20"]
    yield "unit-other-edge", (source.replace("usize(54)", "usize(53)"), 1, 0,
                              {"displaced": 62, "current": 173, "sibling": 211})
    for case, writes, old, first, second, third in (
        ("M25", 1, 34, 12, 88, None),
        ("M30", 1, 34, 12, 88, 45),
        ("M31", 1, 95, 12, None, None),
    ):
        source = cases[case][0].replace("take_first = small < large",
                                        "take_first = large < small")
        expected = {"old": old, "first_mode": first, "first_sibling": 95}
        if second is None:
            expected["first_sibling"] = 88
        else:
            expected.update(second_mode=second, second_sibling=96)
        if third is not None:
            expected.update(third_mode=third)
            expected["third_port.f1"] = 97
        yield case + "-other-edge", (source, writes, 1, expected)
    source = cases["M34"][0].replace("choose_mode(writer, yes, yes, no)",
                                     "choose_mode(writer, no, yes, no)")
    yield "M34-other-edge", (source, 1, 1,
                              {"old": 0, "current": 0, "sibling": 95, "port.f2": 7})


def legacy_coverage():
    for name, expected, writes, exits in (
        ("arm-return", {"early_pos": 171, "early_mark": 31,
                        "onward_pos": 281, "onward_mark": 93}, 0, 1),
        ("two-returns", {**product("first", 171, 31),
                         **product("second", 281, 47)}, 0, 2),
        ("changed-outer", {"first.f0.f0": 109, "first.f0.f1": 41,
                           "first.f1": 407, "first.f2": 71,
                           "second.f0.f0": 109, "second.f0.f1": 71,
                           "second.f1": 109, "second.f2": 71,
                           "original_pos": 109}, 1, 0),
    ):
        path = TESTS / "p2167" / "source" / f"{name}.nl"
        yield name, (path.read_text(), writes, exits, expected)
    # The old exact-same-field renderer's rejection is frozen separately.
    # These sources designate distinct real places. Observe both placements.
    for name, before, alternate, extra in (
        ("wrong_root", 88, 42, product("other", 39, 88)),
        ("wrong_field", 42, 17, {}),
    ):
        text = (TESTS / "p713" / f"{name}.nl").read_text()
        expected = {"before": 111, "current": 205, "sibling": 42, **extra}
        yield name, (text, 1, 0, expected)
        expected = {"before": before, "current": 111, "sibling": alternate}
        if extra:
            expected.update(product("other", 39, 17))
        yield name + "-other-edge", (text.replace("demand < ceiling", "ceiling < demand"),
                                      1, 0, expected)


def rejection(folder, compiler, source, status, diagnostic):
    folder.mkdir()
    input_file = folder / "input.nl"
    input_file.write_text(source)
    existing, absent = folder / "existing.c", folder / "absent.c"
    original = b"/* complete output */\x00\n"
    existing.write_bytes(original)
    before = existing.stat()
    for options in (("--check",), (), ("--emit-c17-to", existing),
                    ("--emit-c17-to", absent)):
        attempt = invoke(compiler, *options, input_file)
        assert attempt.returncode == status and not attempt.stdout, attempt
        assert diagnostic in attempt.stderr, attempt
    after = existing.stat()
    assert existing.read_bytes() == original
    assert (before.st_ino, before.st_mtime_ns, before.st_ctime_ns) == (
        after.st_ino, after.st_mtime_ns, after.st_ctime_ns)
    assert set(folder.iterdir()) == {input_file, existing}


def negatives(root, compiler):
    for name, marker in (
        ("nominal-mismatch", b"P13-IF-RESULT"),
        ("return-type-mismatch", b"P9-RETURN-TYPE"),
        ("ending-scope", b"P8-EXIT-DEPENDENCY"),
    ):
        rejection(root / name, compiler, (R / f"{name}.nl").read_text(), 3, marker)
    # A proved zero is distinct from a dynamic divisor without a nonzero edge.
    for index, (expression, diagnostic) in enumerate((
        ("usize(17) / usize(0)", b"USIZE-DIVISION-ZERO"),
        ("usize(17) % usize(0)", b"USIZE-REMAINDER-ZERO"),
        ("usize(17) / divisor", b"USIZE-DIVISION-NONZERO"),
        ("usize(17) % divisor", b"USIZE-DIVISION-NONZERO"),
        ("usize(17) != u8(17)", b"ADDR-COMPARISON-TYPE"),
    )):
        text = ("fn calculate(divisor: usize) -> unit { "
                f"{expression}; unit }}\nfn main() -> unit {{ unit }}\n")
        rejection(root / f"operator-{index}", compiler, text, 3, diagnostic)


def main(compiler, host, sanitizer, fault_driver):
    compiler = Path(compiler).resolve()
    with TemporaryDirectory(prefix="p2177-checked-if-") as directory:
        root = Path(directory)
        mine = turns()
        if mine():
            observer(root, compiler, host, sanitizer)
        if mine():
            negatives(root, compiler)
        if mine():
            subprocess.run([fault_driver, R / "unilateral.nl", root / "prior.c"],
                           check=True, capture_output=False, timeout=240)
        for collection, cases in ((R, R_CASES), (P, P_CASES)):
            for case_id, source, changes, returns, expected in cases:
                if not mine():
                    continue
                positive(root / case_id, compiler, host, sanitizer,
                         (collection / f"{source}.nl").read_text(),
                         changes, returns, expected, early=case_id == "M20")
                print(case_id, source, flush=True)
        if mine():
            legacy(root / "M07", compiler, host, sanitizer)
        original = (TESTS / "p713" / "one_true.nl").read_text()
        anchor = "   loan_write(alarm@threshold)"
        assert original.count(anchor) == 1
        for case_id, stmt in (
            ("M37", "   usize(1) < usize(4);\n"),
            ("M38", "   let numerator=usize(23);\n   numerator % usize(5);\n"),
        ):
            if not mine():
                continue
            positive(root / case_id, compiler, host, sanitizer,
                     original.replace(anchor, stmt + anchor), 1, 0,
                     {"prior": 8, "present": 64, "retained": 193})
            print(case_id, flush=True)
        for case_id, text, changes, returns, expected in generated_pairwise():
            if not mine():
                continue
            positive(root / case_id, compiler, host, sanitizer, text, changes, returns, expected)
            print(case_id, flush=True)
        for label, args in perturbations():
            if not mine():
                continue
            positive(root / f"J3-{label}", compiler, host, sanitizer, *args)
            print("J3", label, flush=True)
        for label, args in legacy_coverage():
            if not mine():
                continue
            positive(root / f"legacy-{label}", compiler, host, sanitizer, *args)
            print("legacy coverage", label, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
