"""Exercise one real predicate call and the original field across both exits."""

import hashlib
import json
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


test_dir = Path(__file__).resolve().parent
sys.path.insert(0, str(test_dir.parent / "p2143"))
from field_branches import passive, require, run
from c17_native_observation import CALL_OPERAND, source_expression
named_condition = (
    "    let short = too_short(remaining, width);\n"
    "    let decision = short;\n"
    "    let displaced = if (decision) {"
)
short_read_bindings = (
    "        let seen_mode = destination@mode;\n"
    "        let seen_marker = destination@marker;\n"
)
short_read_items = short_read_bindings + "        seen_mode;\n        seen_marker;\n"
write = "loan_write(destination@mode) { |slot| replace(slot, u8(173)) }"


def comparison_observer(code, remaining, direct):
    calls = list(re.finditer(
        rf"const _Bool (nl_call_\d+) = nl_fn_\d+\(({CALL_OPERAND}), ({CALL_OPERAND})\);",
        code,
    ))
    require(len(calls) == 1, "one real two-argument Bool call")
    call = calls[0]
    result, first, second = call.groups()
    require(re.fullmatch(r"\(?nl_local_\d+ - nl_local_\d+\)?",
                         source_expression(code[:call.start()], first)),
            "first actual is the evaluated residual")
    condition = result
    if not direct:
        copies = re.search(
            rf"const _Bool (nl_local_\d+) = {result};\n"
            rf"    \(void\)\1;\n    const _Bool (nl_local_\d+) = \1;",
            code,
        )
        require(copies is not None, "the actual Bool reaches the caller through Copy")
        condition = copies[2]
    observed = (
        code[:call.end()]
        + f"\n    if ({first} != {remaining} || {second} != 54 || "
          f"{result} != {int(remaining < 54)}) exit(91);"
        + code[call.end():]
    )
    return observed, condition


def observe_short_reads(code, field_order, initial, evidence, condition):
    require([event["change"] for event in evidence["streams"][0]["events"]]
            == [False, False], "two genuine terminal Reads and no Change")
    header = re.search(rf"    if \({re.escape(condition)}\) \{{\n", code)
    require(header is not None, "the actual predicate selects the Read arm")
    end = code.index("    } else {", header.end())
    arm = code[header.end():end]
    reads = list(re.finditer(
        rf"const uint8_t (nl_local_\d+) = nl_local_{evidence['base']}\.f([01]);",
        arm,
    ))
    require([int(read[2]) for read in reads] == field_order,
            "one Copy from each actual original field in source order")
    for read in reversed(reads):
        arm = (arm[:read.end()]
               + f"\n        if ({read[1]} != {initial[int(read[2])]}) exit(91);"
               + arm[read.end():])
    return code[:header.end()] + arm + code[end:]


def positive(compiler, probe, cc, sanitizer, source, remaining, direct, index,
             short_read_order=None):
    checked = run([compiler, "--check", source])
    require(checked.returncode == 0 and not checked.stdout and not checked.stderr, checked)
    emitted = run([compiler, source])
    require(emitted.returncode == 0 and emitted.stdout and not emitted.stderr, emitted)
    target = source.with_suffix(".saved.c")
    target.write_bytes(b"previous complete C17 output\n")
    named = run([compiler, "--emit-c17-to", target, source])
    require(named.returncode == 0 and not named.stdout and not named.stderr
            and target.read_bytes() == emitted.stdout, named)
    owned = run([probe, source])
    require(owned.returncode == 0 and not owned.stderr, owned)
    evidence = json.loads(owned.stdout)
    require([stream["changes"] for stream in evidence["streams"]] == [0, 1, 1],
            "zero terminal Change, one normal Change, one proof replay")
    initial = [62, 211] if index == 0 else [211, 62]
    current = initial.copy()
    current[index] = 173
    oracle = {"normal_arm": 1, "taken": int(remaining >= 54), "index": index,
              "initial": initial, "normal_post": current, "old": 62,
              "terminal_store": None}
    code = emitted.stdout.decode()
    traced, condition = comparison_observer(code, remaining, direct)
    if short_read_order is not None:
        traced = observe_short_reads(traced, short_read_order, initial, evidence, condition)
    traced = passive(traced, evidence, oracle, condition)
    for label, text in (("pristine", code), ("observed", traced)):
        c_source = source.with_suffix(f".{label}.c")
        c_source.write_text(text)
        exe = c_source.with_suffix(".out")
        for opt in ("-O0", "-O2"):
            flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", opt]
            if sanitizer != "none":
                flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                          "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
            built = run([cc, *flags, c_source, "-o", exe])
            require(built.returncode == 0, built)
            guest = run([exe])
            require(guest.returncode == 0 and not guest.stdout and not guest.stderr, guest)
    print(json.dumps({"source": source.name, "remaining": remaining, "width": 54,
                      "taken": oracle["taken"], "C17": hashlib.sha256(emitted.stdout).hexdigest(),
                      "short_read_order": short_read_order,
                      "owned": evidence, "native": "pristine and observed O0/O2"}))


def negative(compiler, source, check, diagnostic):
    checked = run([compiler, "--check", source])
    require(checked.returncode == check and not checked.stdout, checked)
    if check:
        require(diagnostic in checked.stderr, checked)
    emitted = run([compiler, source])
    status = check or 4
    require(emitted.returncode == status and not emitted.stdout
            and diagnostic in emitted.stderr, emitted)
    old = source.with_suffix(".saved.c")
    absent = source.with_suffix(".absent.c")
    sentinel = b"previous complete C17 output\n"
    old.write_bytes(sentinel)
    before = old.stat()
    for path in (old, absent):
        rejected = run([compiler, "--emit-c17-to", path, source])
        require(rejected.returncode == status and not rejected.stdout
                and diagnostic in rejected.stderr, rejected)
    after = old.stat()
    require(old.read_bytes() == sentinel and not absent.exists()
            and (before.st_ino, before.st_mtime_ns, before.st_ctime_ns)
            == (after.st_ino, after.st_mtime_ns, after.st_ctime_ns),
            "rejection preserves existing output and leaves absent output absent")
    print(json.dumps({"source": source.name, "CHECK": check, "C17": status,
                      "diagnostic": diagnostic.decode(), "no_clobber": True}))


def main():
    compiler, probe, cc, sanitizer, *mode = sys.argv[1:]
    assert mode in ([], ["trial9"])
    current = (runpy.run_path(str(test_dir.parent / "p2177/if_coverage.py"))["observe"]
               if mode else None)
    original = (test_dir / "decoder.nl").read_text()
    unsupported = b"[V1-BACKEND-UNSUPPORTED]"
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        for name, remaining, direct, index in (
            ("short", 53, False, 0), ("equal", 54, False, 0),
            ("fit", 55, False, 0), ("direct", 55, True, 0),
            ("second-field", 55, False, 1),
        ):
            text = original.replace("usize(203)", f"usize({remaining + 150})")
            if direct:
                text = text.replace(named_condition,
                                    "    let displaced = if (too_short(remaining, width)) {")
            if index == 1:
                text = text.replace("mode: u8, marker: u8", "marker: u8, mode: u8")
            path = folder / f"{name}.nl"
            path.write_text(text)
            positive(compiler, probe, cc, sanitizer, path, remaining, direct, index)

        for name, remaining, direct, index in (
            ("reads-short", 53, False, 0),
            ("reads-equal", 54, False, 0),
            ("reads-fit", 55, False, 0),
            ("reads-direct-second-field", 53, True, 1),
        ):
            text = original.replace("usize(203)", f"usize({remaining + 150})")
            reads = short_read_items
            if direct:
                text = text.replace(named_condition,
                                    "    let displaced = if (too_short(remaining, width)) {")
            if index == 1:
                text = text.replace("mode: u8, marker: u8", "marker: u8, mode: u8")
                reads = short_read_bindings
            path = folder / f"{name}.nl"
            path.write_text(text.replace("        return unit;",
                                         reads + "        return unit;"))
            positive(compiler, probe, cc, sanitizer, path, remaining, direct, index,
                     [index, 1 - index])

        staged = original.replace("        return unit;",
                                  short_read_items + "        return unit;")
        value_if = ("    let displaced = if (decision) {\n"
                    "        return unit;\n"
                    f"    }} else {{\n        {write}\n    }};")
        require(original.count(value_if) == 1, "the value IF changed")
        unit_guard = original.replace(
            value_if,
            ("    if (decision) { return unit; } else { unit };\n"
             f"    let displaced = {write};"),
        )
        inline_unit_guard = unit_guard.replace(
            "    let short = too_short(remaining, width);\n"
            "    let decision = short;\n"
            "    if (decision)", "    if (remaining < width)",
        )
        for name, text, check, diagnostic in (
            ("both-literal", original.replace("extent - cursor", "usize(53)"),
             0, unsupported),
            ("reversed", original.replace("too_short(remaining, width)",
                                          "too_short(width, remaining)"),
             0, unsupported),
            ("before-if-write", original.replace("    let short =",
                "    loan_write(destination@mode) { |slot| replace(slot, u8(77)) };\n"
                "    let short ="), 0, unsupported),
            ("terminal-write", original.replace("        return unit;",
                "        loan_write(destination@mode) { |slot| replace(slot, u8(77)) };\n"
                "        return unit;"), 0, unsupported),
            ("same-field-twice", staged.replace("seen_marker = destination@marker",
                                                "seen_marker = destination@mode"),
             0, unsupported),
            ("second-read-missing", staged.replace("        let seen_marker = destination@marker;\n",
                                                   "").replace("        seen_marker;\n", ""),
             0, unsupported),
            ("reads-before-terminal-write", staged.replace("        return unit;",
                "        loan_write(destination@mode) { |slot| replace(slot, u8(77)) };\n"
                "        return unit;"), 0, unsupported),
            ("reads-before-unsupported-tail", staged.replace("return unit;", "{ return unit; }"),
             0, unsupported),
            ("reads-transposed", staged.replace("remaining: usize, requested: usize",
                                                "requested: usize, remaining: usize")
                                       .replace("too_short(remaining, width)",
                                                "too_short(width, remaining)"),
             0, unsupported),
            ("unit-guard-registered", unit_guard, 0, unsupported),
            ("unit-guard-inline", inline_unit_guard, 0, unsupported),
            ("underflow", original.replace("usize(203)", "usize(149)"),
             3, b"[USIZE-SUBTRACTION-UNDERFLOW]"),
        ):
            path = folder / f"{name}.nl"
            path.write_text(text)
            if not current or not current("p2095", path, folder, compiler, cc, sanitizer):
                negative(compiler, path, check, diagnostic)

        fit = original.replace("usize(203)", "usize(205)")
        for condition, source in (
            ("registered", fit),
            ("comparison", fit.replace(named_condition,
                                       "    let displaced = if (remaining < width) {")),
        ):
            replace = "replace(slot, u8(173))"
            loan = write
            for name, operand, replacement in (
                ("named-displaced", replace, "let old = " + replace + "; old"),
                ("separate-value", replace, replace + "; u8(39)"),
                ("incoming-block", replace, "replace(slot, { u8(173) })"),
                ("loan-binding-block", replace,
                 "let next = { u8(173) }; replace(slot, next)"),
                ("arm-binding-block", loan,
                 "let next = { u8(173) }; " + loan.replace("u8(173)", "next")),
                ("arm-result-block", loan, "{ " + loan + " }"),
                ("terminal-block", "return unit;", "{ return unit; }"),
            ):
                path = folder / f"{condition}-{name}.nl"
                require(source.count(operand) == 1, name)
                path.write_text(source.replace(operand, replacement))
                if not current or not current("p2095", path, folder, compiler, cc, sanitizer):
                    negative(compiler, path, 0, unsupported)


if __name__ == "__main__":
    main()
