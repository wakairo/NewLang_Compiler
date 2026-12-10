"""One real field Copy before the sole normally reached write loan."""

import hashlib
import json
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


directory = Path(__file__).resolve().parent
registered_condition = (
    "    let result = insufficient(remaining, width);\n"
    "    let short = result;\n"
    "    let displaced = if (short) {"
)
read_binding = "        let observed = parcel@band;\n"
read_items = read_binding + "        observed;\n"
write = "loan_write(parcel@band) { |cell| replace(cell, u8(132)) }"


def cases():
    template = (directory / "caller.nl").read_text()
    assert template.count(registered_condition) == template.count(read_items) == 1

    def inline(source):
        return source.replace(
            registered_condition, "    let displaced = if (remaining < width) {"
        )

    def good(name, source, remaining, read_index, update_index=0, comparison="named",
             supported_before=False, new_value=132):
        return (name, source.replace("usize(276)", f"usize({211 + remaining})"), {
            "remaining": remaining, "read_index": read_index,
            "update_index": update_index, "comparison": comparison,
            "new_value": new_value,
            "check": 0, "before": 0 if supported_before else 4, "after": 0,
        })

    sibling = template.replace(read_binding, read_binding.replace("@band", "@service"))
    prior = template.replace(read_items, "")
    second = template.replace("band: u8, service: u8", "service: u8, band: u8")
    direct_second = second.replace(
        registered_condition, "    let displaced = if (insufficient(remaining, width)) {"
    ).replace(read_items, read_binding)

    yield good("target-short", template, 63, 0)
    yield good("target-equal", template, 64, 0)
    yield good("target-fit", template, 65, 0)
    yield good("sibling-fit", sibling, 65, 1)
    composed = sibling.replace("        observed;\n", "").replace(
        "replace(cell, u8(132))", "replace(cell, observed)"
    )
    yield good("sibling-feeds-replace", composed, 65, 1, new_value=218)
    yield good("second-field-direct-fit", direct_second, 65, 1, 1, "direct")
    yield good("inline-target-fit", inline(template), 65, 0,
               comparison="inline", supported_before=True)
    yield good("inline-sibling-fit", inline(sibling), 65, 1,
               comparison="inline", supported_before=True)
    yield good("no-read-fit", prior, 65, None, supported_before=True)

    unit_guard = template.replace(
        "    let displaced = if (short) {", "    if (short) {"
    ).replace(f"    }} else {{\n{read_items}        {write}\n    }};",
              f"    }} else {{ unit }};\n    let displaced = {write};")
    different_original = template.replace(
        "    let extent", "    let other = ParcelMeta{band: u8(57), service: u8(218)};\n"
        "    let extent"
    ).replace(read_binding, read_binding.replace("parcel@", "other@"))
    for name, source in (
        ("different-original", different_original),
        ("two-reads", template.replace(read_items, read_items +
                                       "        let extra = parcel@service;\n        extra;\n")),
        ("read-inside-loan", sibling.replace(
            read_items.replace("@band", "@service") + "        " + write,
            "        loan_write(parcel@band) { |cell|\n"
            "            let observed = parcel@service;\n"
            "            observed;\n"
            "            replace(cell, u8(132))\n"
            "        }",
        )),
        ("read-after-loan", template.replace(
            read_items + "        " + write,
            f"        let displaced_here = {write};\n{read_items}        displaced_here",
        )),
        ("two-writes", template.replace("        " + write,
                                        f"        {write};\n        {write}")),
        ("read-through-block", template.replace(
            read_binding, "        let observed = { parcel@band };\n"
        )),
        ("terminal-tail", template.replace("return unit;", "{ return unit; }")),
        ("unit-outer-write", unit_guard),
    ):
        assert source != template, name
        yield name, source, {"check": 0, "before": 4, "after": 4}


def native_proof(compiler, probe, cc, sanitizer, path, expected, support):
    require, run = support["require"], support["run"]
    emitted = run([compiler, path])
    require(emitted.returncode == 0 and emitted.stdout and not emitted.stderr, emitted)
    named = path.with_suffix(".saved.c")
    named.write_bytes(b"prior output\n")
    saved = run([compiler, "--emit-c17-to", named, path])
    require(saved.returncode == 0 and not saved.stdout and not saved.stderr
            and named.read_bytes() == emitted.stdout, saved)
    owned = run([probe, path])
    require(owned.returncode == 0 and not owned.stderr, owned)
    evidence = json.loads(owned.stdout)
    require([stream["changes"] for stream in evidence["streams"]] == [0, 1, 1],
            "one actual write, one replay and zero short-arm writes")
    patterns = [True] if expected["read_index"] is None else [False, True]
    require(all([event["change"] for event in stream["events"]] == patterns
                for stream in evidence["streams"][1:]), "actual and replay event order")
    code = emitted.stdout.decode()
    actuals = re.findall(
        r"const _Bool (nl_call_\d+) = nl_fn_\d+\((nl_local_\d+), (nl_local_\d+)\);", code
    )
    if expected["comparison"] == "inline":
        require(not actuals, "inline comparison control")
        condition = re.findall(r"^    if \((\(nl_less_left_\d+ < nl_less_right_\d+\))\) \{$",
                               code, re.M)
        require(len(condition) == 1, "one inline comparison IF")
        condition = condition[0]
    else:
        require(len(actuals) == 1, "one actual registered predicate")
        result, remaining, width = actuals[0]
        copies = re.findall(
            rf"const _Bool (nl_local_\d+) = {result};\n"
            rf"    \(void\)\1;\n    const _Bool (nl_local_\d+) = \1;", code
        )
        if expected["comparison"] == "direct":
            require(not copies, "direct condition")
            condition = result
        else:
            require(len(copies) == 1, "the genuine Bool is copied into the guard")
            condition = copies[0][1]
        call = re.search(rf"const _Bool {result} = nl_fn_\d+\({remaining}, {width}\);", code)
        require(call is not None, "checked residual and width actuals")
        short = int(expected["remaining"] < 64)
        code = (code[:call.end()]
                + f"\n    if ({remaining} != {expected['remaining']} || {width} != 64 || "
                  f"{result} != {short}) exit(91);"
                + code[call.end():])
    index = expected["update_index"]
    initial = [57, 218] if index == 0 else [218, 57]
    post = initial.copy()
    post[index] = expected["new_value"]
    code = support["observe_short_reads"](code, [index, 1 - index], initial,
                                          evidence, condition)
    read_index = expected["read_index"]
    if read_index is not None:
        start = code.index("    } else {")
        loan = code.index("uint8_t *const", start)
        reads = list(re.finditer(
            rf"const uint8_t (nl_local_\d+) = nl_local_{evidence['base']}\.f([01]);",
            code[start:loan],
        ))
        require(len(reads) == 1 and int(reads[0][2]) == read_index,
                "read the actual original field before opening the loan")
        read = reads[0]
        where = start + read.end()
        code = (code[:where]
                + f"\n        if ({read[1]} != {initial[read_index]}) exit(91);"
                + code[where:])
        if expected["new_value"] != 132:
            ref = evidence["streams"][1]["events"][-1]["ref"]
            assignment = f"*nl_local_{ref} = {read[1]};"
            require(code.count(assignment) == 1, "the issued Copy supplies Replace")
            # The shared passive observer matches literal stores. Its separate
            # instrumented copy uses the checked value after asserting the
            # actual Copy, while pristine C preserves the original assignment.
            code = code.replace(assignment,
                                f"*nl_local_{ref} = {expected['new_value']};")
    taken = int(expected["remaining"] >= 64)
    observed = support["passive"](code, evidence, {
        "normal_arm": 1, "taken": taken, "index": index, "initial": initial,
        "normal_post": post, "old": 57, "terminal_store": None,
    }, re.escape(condition))
    for variant, text in (("pristine", emitted.stdout.decode()), ("observed", observed)):
        c_source = path.with_suffix(f".{variant}.c")
        c_source.write_text(text)
        for opt in ("-O0", "-O2"):
            exe = c_source.with_suffix(".out")
            flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", opt]
            if sanitizer != "none":
                flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                          "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
            built = run([cc, *flags, c_source, "-o", exe])
            require(built.returncode == 0, built)
            guest = run([exe])
            require(guest.returncode == 0 and not guest.stdout and not guest.stderr, guest)
            exe.unlink()
    return {"c_sha256": hashlib.sha256(emitted.stdout).hexdigest(),
            "native": 4, "changes": taken, "owned": evidence}


def main():
    compiler, probe, cc, sanitizer, *mode = sys.argv[1:]
    assert mode in ([], ["trial9"])
    current = (runpy.run_path(str(directory.parent / "p2177/if_coverage.py"))["observe"]
               if mode else None)
    support = runpy.run_path(str(directory.parent / "p2095/run.py"))
    require, run = support["require"], support["run"]
    with TemporaryDirectory() as tmp:
        for name, source, expected in cases():
            path = Path(tmp) / (name + ".nl")
            path.write_text(source)
            if expected["after"] == 0:
                checked = run([compiler, "--check", path])
                require(checked.returncode == 0 and not checked.stdout and not checked.stderr, checked)
                row = native_proof(compiler, probe, cc, sanitizer, path, expected, support)
            elif current and current("p2103", path, Path(tmp), compiler, cc, sanitizer):
                continue
            else:
                support["negative"](compiler, path, expected["check"],
                                    b"[V1-BACKEND-UNSUPPORTED]")
                row = {"refusal": expected["after"], "no_clobber": True}
            print(json.dumps({"case": name, **row}, sort_keys=True))


if __name__ == "__main__":
    main()
