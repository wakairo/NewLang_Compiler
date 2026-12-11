"""Exercise checked input and layout lengths through a registered short guard."""

import hashlib
import json
from pathlib import Path
import re
import runpy
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "support"))
from c17_native_observation import CALL_OPERAND, comparison_headers, source_expression
from tempfile import TemporaryDirectory


directory = Path(__file__).resolve().parent
width_binding = (
    "    let field_end = usize(23);\n"
    "    let field_start = usize(7);\n"
    "    let required = field_end - field_start;"
)
guard = (
    "    let insufficient = needs_more(available, required);\n"
    "    let short = insufficient;\n"
    "    let displaced = if (short)"
)
write = "loan_write(tag@route) { |slot| replace(slot, u8(146)) }"
pre_read = "        let observed = tag@version;\n        observed;\n"


def cases():
    original = (directory / "caller.nl").read_text()
    assert all(original.count(fragment) == 1 for fragment in (width_binding, guard, write))

    def good(name, available=17, field_end=23, form="named", literal=False,
             sibling_read=False, second=False, before=4):
        source = original
        if literal:
            source = source.replace(width_binding, "    let required = usize(16);")
        else:
            source = source.replace("let field_end = usize(23);",
                                    f"let field_end = usize({field_end});")
        source = source.replace("let input_end = usize(146);",
                                f"let input_end = usize({129 + available});")
        if form == "inline":
            source = source.replace(guard, "    let displaced = if (available < required)")
        if form == "direct":
            source = source.replace(guard,
                                    "    let displaced = if (needs_more(available, required))")
        if sibling_read:
            source = source.replace(f"        {write}", pre_read + f"        {write}")
        if second:
            source = source.replace("route: u8, version: u8", "version: u8, route: u8")
        return name, source, {
            "available": available, "required": field_end - 7, "form": form,
            "literal_width": literal, "pre_read": sibling_read,
            "update_index": int(second), "check": 0, "before": before,
            "private": 4 if sibling_read and form != "inline" else 0, "after": 0,
        }

    yield good("dual-short", available=15)
    yield good("dual-equal", available=16)
    yield good("dual-fit")
    yield good("field-end-only", field_end=25)
    yield good("dual-direct-second-field", form="direct", second=True)
    yield good("literal-width-fit", literal=True, before=0)
    yield good("inline-fit", form="inline", before=0)
    yield good("inline-field-end-only", field_end=25, form="inline", before=0)
    yield good("literal-pre-read-fit", literal=True, sibling_read=True)
    yield good("dual-pre-read-fit", sibling_read=True)
    yield good("inline-pre-read-fit", form="inline", sibling_read=True, before=0)

    unit_guard = (
        original.replace("    let displaced = if (short)", "    if (short)")
        .replace(f"    }} else {{\n        {write}\n    }};",
                 f"    }} else {{ unit }};\n    let displaced = {write};")
    )
    for name, source, check, diagnostic in (
        ("input-underflow", original.replace("let input_end = usize(146);",
                                             "let input_end = usize(128);"),
         3, "USIZE-SUBTRACTION-UNDERFLOW"),
        ("field-underflow", original.replace("let field_end = usize(23);",
                                             "let field_end = usize(6);"),
         3, "USIZE-SUBTRACTION-UNDERFLOW"),
        ("literal-available", original.replace("let available = input_end - cursor;",
                                               "let available = usize(17);"),
         0, "V1-BACKEND-UNSUPPORTED"),
        ("addition-width", original.replace("field_end - field_start",
                                            "field_end + field_start"),
         0, "V1-BACKEND-UNSUPPORTED"),
        ("extra-change", original.replace(f"        {write}",
                                          f"        {write};\n        {write}"),
         0, "V1-BACKEND-UNSUPPORTED"),
        ("unit-outer-write", unit_guard, 0, "V1-BACKEND-UNSUPPORTED"),
    ):
        assert source != original, name
        yield name, source, {"check": check, "before": check or 4,
                             "private": check or 4, "after": check or 4,
                             "diagnostic": diagnostic}


def observe_guard(text, case, require):
    available, required = case["available"], case["required"]
    short = int(available < required)
    if case["form"] == "inline":
        headers = list(comparison_headers(text))
        require(len(headers) == 1, "the inline guard compares the two actual lengths")
        match, lhs, rhs = headers[0]
        check = f"    if ({lhs} != {available} || {rhs} != {required}) exit(91);\n"
        return text[:match.start()] + check + text[match.start():], match[1]

    calls = list(re.finditer(
        rf"const _Bool (nl_call_\d+) = nl_fn_\d+\(({CALL_OPERAND}), ({CALL_OPERAND})\);",
        text,
    ))
    require(len(calls) == 1, "one real registered guard")
    call = calls[0]
    result, lhs, rhs = call.groups()
    prefix = text[:call.start()]
    require(re.fullmatch(r"\(?nl_local_\d+ - nl_local_\d+\)?", source_expression(prefix, lhs)),
            "first actual is the checked input-end difference")
    if not case["literal_width"]:
        require(re.fullmatch(r"\(?nl_local_\d+ - nl_local_\d+\)?", source_expression(prefix, rhs)),
                "second actual is the checked field-end difference")
    condition = result
    if case["form"] == "named":
        copy = re.search(
            rf"const _Bool (nl_local_\d+) = {result};\n"
            rf"    \(void\)\1;\n    const _Bool (nl_local_\d+) = \1;", text,
        )
        require(copy is not None, "a Copy of the registered guard result selects the arm")
        condition = copy[2]
    check = (f"\n    if ({lhs} != {available} || {rhs} != {required} || "
             f"{result} != {short}) exit(91);")
    return text[:call.end()] + check + text[call.end():], condition


def positive(compiler, probe, cc, sanitizer, path, case, support):
    require, run = support["require"], support["run"]
    checked = run([compiler, "--check", path])
    require(checked.returncode == 0 and not checked.stdout and not checked.stderr, checked)
    emitted = run([compiler, path])
    require(emitted.returncode == 0 and emitted.stdout and not emitted.stderr, emitted)
    saved = path.with_suffix(".named.c")
    saved.write_bytes(b"previous complete C output\n")
    stored = run([compiler, "--emit-c17-to", saved, path])
    require(stored.returncode == 0 and not stored.stdout and not stored.stderr
            and saved.read_bytes() == emitted.stdout, stored)
    owned = run([probe, path])
    require(owned.returncode == 0 and not owned.stderr, owned)
    evidence = json.loads(owned.stdout)
    patterns = [False, True] if case["pre_read"] else [True]
    require([stream["changes"] for stream in evidence["streams"]] == [0, 1, 1],
            "zero terminal Changes and one in each continuing stream")
    require(all([event["change"] for event in stream["events"]] == patterns
                for stream in evidence["streams"][1:]), "issued event order")

    pristine = emitted.stdout.decode()
    observed, condition = observe_guard(pristine, case, require)
    index = case["update_index"]
    initial = [41, 207] if index == 0 else [207, 41]
    post = initial.copy()
    post[index] = 146
    observed = support["observe_short_reads"](
        observed, [index, 1 - index], initial, evidence, condition,
    )
    if case["pre_read"]:
        start = observed.index("    } else {")
        loan = observed.index("uint8_t *const ", start)
        match = re.search(
            rf"const uint8_t (nl_local_\d+) = nl_local_{evidence['base']}\.f{1-index};",
            observed[start:loan],
        )
        require(match is not None, "the original sibling is copied before the write loan")
        end = start + match.end()
        observed = observed[:end] + f"\n        if ({match[1]} != 207) exit(91);" + observed[end:]
    taken = int(case["available"] >= case["required"])
    observed = support["passive"](observed, evidence, {
        "normal_arm": 1, "taken": taken, "index": index, "initial": initial,
        "normal_post": post, "old": 41, "terminal_store": None,
    }, re.escape(condition))

    for label, source in (("pristine", pristine), ("observed", observed)):
        c_source = path.with_suffix(f".{label}.c")
        c_source.write_text(source)
        exe = c_source.with_suffix(".out")
        for opt in ("-O0", "-O2"):
            flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", opt]
            if sanitizer != "none":
                flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                          "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
            compiled = run([cc, *flags, c_source, "-o", exe])
            require(compiled.returncode == 0, compiled)
            executed = run([exe])
            require(executed.returncode == 0 and not executed.stdout and not executed.stderr,
                    executed)
    return {"c_sha256": hashlib.sha256(emitted.stdout).hexdigest(),
            "native": 4, "changes": taken, "owned": evidence}


def main():
    compiler, probe, cc, sanitizer, *mode = sys.argv[1:]
    assert mode in ([], ["trial9"])
    current = (runpy.run_path(str(directory.parent / "p2177/if_coverage.py"))["observe"]
               if mode else None)
    support = runpy.run_path(str(directory.parent / "p2095/run.py"))
    with TemporaryDirectory() as root:
        for name, source, case in cases():
            path = Path(root) / f"{name}.nl"
            path.write_text(source)
            if case["after"] == 0:
                result = positive(compiler, probe, cc, sanitizer, path, case, support)
                print(json.dumps({"case": name, **result}, sort_keys=True))
            elif not current or not current("p2106", path, Path(root), compiler, cc, sanitizer):
                support["negative"](compiler, path, case["check"],
                                    f"[{case['diagnostic']}]".encode())


if __name__ == "__main__":
    main()
