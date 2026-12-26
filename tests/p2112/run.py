"""Observe the scan and the actual staged Copy in ordinary generated C17."""

import hashlib
import json
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

from cases import case as scan_case, cases


directory = Path(__file__).resolve().parent
sys.path.insert(0, str(directory.parent / "support"))
from c17_native_observation import CALL_OPERAND, call_operand

support = runpy.run_path(str(directory.parent / "p2095/run.py"))
require, run, passive = (support[name] for name in ("require", "run", "passive"))


def insert(code, offset, text):
    return code[:offset] + text + code[offset:]


def guard_observation(code, case, initial):
    if case["form"] == "registered":
        call = re.search(
            rf"const _Bool (nl_call_\d+) = nl_fn_\d+\(({CALL_OPERAND}), ({CALL_OPERAND})\);",
            code,
        )
        require(call is not None, "a real two-argument call supplies the guard")
        result, remaining, width = call.groups()
        binding = re.search(rf"const _Bool (nl_local_\d+) = {result};", code)
        require(binding is not None, "the caller uses the registered result Copy")
        code = insert(code, call.end(),
                      f"\n    assert({remaining} == {36 - case['cursor']} && "
                      f"{width} == {case['width']} && {result} == {int(case['short'])});")
        return code, binding[1], ""

    exit_copy = re.search(r"NL_SCALAR_RESULT\((nl_local_\d+)\);", code)
    operands = re.search(
        r"const size_t (nl_less_left_\d+) = ([^;]+);\n"
        r"    const size_t (nl_less_right_\d+) = (nl_local_\d+);", code,
    )
    require(exit_copy and operands and exit_copy.end() < operands.start(),
            "the actual scan exit precedes the ordered comparison")
    left, bound, right, cursor = operands.groups()
    prefix = code[:operands.start()]
    require(re.search(rf"const size_t {cursor} = {exit_copy[1]};", prefix),
            "real normal-exit Copy supplies the right operand")
    if case["form"] != "literal":
        definitions = dict(re.findall(r"const size_t (nl_local_\d+) = ([^;]+);", prefix))
        subtraction = re.fullmatch(r"\(nl_local_\d+ - (nl_local_\d+)\)",
                                   definitions.get(bound, ""))
        require(subtraction and re.fullmatch(r"\(nl_local_\d+ - nl_local_\d+\)",
                                             definitions.get(subtraction[1], "")),
                "the bound uses the actual two checked layout differences")
    code = insert(code, operands.end(),
                  f"\n    assert(scan_exits == 1 && {left} == {case['last_start']} && "
                  f"{right} == {case['cursor']});")
    comparison = f"({left} < {right})"
    condition = comparison
    if case["form"] != "direct":
        binding = re.search(rf"const _Bool (nl_local_\d+) = {re.escape(comparison)};", code)
        require(binding is not None, "the caller uses the actual comparison Copy")
        condition = binding[1]
    trace = ", ".join(map(str, case["trace"]))
    hooks = f"""
static const size_t scan_trace[] = {{ {trace} }};
static size_t scan_phases, scan_exits;

static void scan_phase(size_t cursor, uint8_t active, uint8_t staged)
{{
    assert(active == {initial[0]} && staged == {initial[1]});
    assert(scan_exits == 0 && scan_phases < sizeof(scan_trace) / sizeof(*scan_trace)
           && cursor == scan_trace[scan_phases]);
    ++scan_phases;
}}

static void scan_exit(size_t cursor)
{{
    assert(scan_exits == 0 && scan_phases == sizeof(scan_trace) / sizeof(*scan_trace)
           && cursor == {case["cursor"]});
    ++scan_exits;
}}

#define NL_SCALAR_PHASE(v) scan_phase((v), *observer_0, *observer_1)
#define NL_SCALAR_RESULT(v) scan_exit((v))
"""
    return code, condition, hooks


def observe(code, evidence, case):
    index, staged = case["index"], case["staged"]
    initial = [67, staged] if index == 0 else [staged, 67]
    post = initial.copy()
    sibling_input = case["incoming"] == "sibling"
    post[index] = staged if sibling_input else 147
    taken = int(not case["short"])
    guards, condition, hooks = guard_observation(code, case, initial)

    if sibling_input:
        header = re.search(rf"^    if \({re.escape(condition)}\) \{{", guards, re.M)
        require(header is not None, "the guarded field IF exists")
        normal = guards.index("    } else {", header.end())
        loan = guards.index("uint8_t *const", normal)
        read = list(re.finditer(
            rf"const uint8_t (nl_local_\d+) = nl_local_{evidence['base']}\.f{1 - index};",
            guards[normal:loan],
        ))
        require(len(read) == 1, "one Read of the original sibling before borrowing")
        saved = read[0][1]
        guards = insert(guards, normal + read[0].end(),
                        f"\n        ++staged_reads;\n        assert({saved} == {staged});")
        change = evidence["streams"][1]["events"][-1]
        ref = f"nl_local_{change['ref']}"
        stores = list(re.finditer(rf"\*{ref} = ([^;]+);", guards))
        require(len(stores) == 1 and
                call_operand(guards[:stores[0].start()], stores[0][1]) == saved,
                "the exact staged Copy supplies the sole write")

    observed = passive(guards, evidence, {
        "normal_arm": 1, "taken": taken, "index": index, "initial": initial,
        "normal_post": post, "old": 67, "terminal_store": None,
    }, re.escape(condition))
    if sibling_input:
        call = re.search(r"^    nl_fn_\d+\(\);", observed, re.M)
        require(call is not None, "the native entry invokes the actual caller")
        observed = insert(observed, call.end(), f"\n    assert(staged_reads == {taken});")
        hooks = "static size_t staged_reads;\n" + hooks
    binding = evidence["binding"]
    retained = re.search(rf"const uint8_t (nl_local_\d+) = nl_local_{binding};", observed)
    require(retained is not None, "a later Copy uses the displaced value")
    observed = insert(observed, retained.end(), f"\n    assert({retained[1]} == 67);")
    return "#include <assert.h>\n#include <stddef.h>\n#include <stdint.h>\n" + hooks + observed


def positive(compiler, probe, cc, sanitizer, path, case):
    check = run([compiler, "--check", path])
    require(check.returncode == 0 and not check.stdout and not check.stderr, check)
    emitted = run([compiler, path])
    require(emitted.returncode == 0 and emitted.stdout and not emitted.stderr, emitted)
    output = path.with_suffix(".named.c")
    output.write_bytes(b"previous complete C17 output\n")
    named = run([compiler, "--emit-c17-to", output, path])
    require(named.returncode == 0 and not named.stdout and not named.stderr
            and output.read_bytes() == emitted.stdout, named)
    public = run([probe, path])
    require(public.returncode == 0 and not public.stderr, public)
    owned = json.loads(public.stdout)
    expected = [False, True] if case["incoming"] == "sibling" else [True]
    order = [[event["change"] for event in stream["events"]] for stream in owned["streams"]]
    require(order == [[], expected, expected], "normal and replay carry the same event order")
    code = emitted.stdout.decode()
    observed = observe(code, owned, case)
    for label, text in (("pristine", code), ("observed", observed)):
        c_source = path.with_suffix(f".{label}.c")
        c_source.write_text(text)
        executable = c_source.with_suffix(".out")
        for opt in ("-O0", "-O2"):
            flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", opt]
            if sanitizer != "none":
                flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                          "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
            compiled = run([cc, *flags, c_source, "-o", executable])
            require(compiled.returncode == 0, compiled)
            guest = run([executable])
            require(guest.returncode == 0 and not guest.stdout and not guest.stderr, guest)
        executable.unlink()
    print(json.dumps({
        "case": path.stem, "cursor": case["cursor"], "last_start": case["last_start"],
        "writes": int(not case["short"]), "old": owned["old"], "current": owned["current"],
        "events": order, "c_sha256": hashlib.sha256(emitted.stdout).hexdigest(), "native": 4,
    }, sort_keys=True))


def ordinary_scan_pair(native, root, compiler, cc, sanitizer, path, source, case):
    name = path.stem
    reverse = case["form"] == "reversed"
    incoming = case["incoming"]
    staged = case["staged"]
    stores = [(67, staged)]
    if incoming == "two-writes":
        stores.append((staged, staged))
    # The reversed comparison has different semantics. It returns at 15 < 18
    # and reaches the normal path when the cursor is 21.
    normal_cursor, return_cursor = (21, 15) if reverse else (15, 21)
    _, sibling, _ = scan_case(name, 21, form=case["form"], incoming=incoming)
    normal, terminal = (sibling, source) if reverse else (source, sibling)
    after = dict(exit_cursor=normal_cursor, last_start=18, short=0,
                 displaced=stores[-1][0], old=stores[-1][0],
                 active=staged, staged=staged)
    unchanged = {"destination.f0": 67, "destination.f1": staged,
                 "exit_cursor": return_cursor, "last_start": 18, "short": 1}
    if incoming == "other-original":
        other = {"other.f0": 67, "other.f1": staged}
        after.update(other)
        unchanged.update(other)
    store = ("destination.f0", stores)
    native(root / (name + "-normal"), compiler, cc, sanitizer, normal,
           len(stores), 0, after, branch=2, store=store)
    native(root / (name + "-return"), compiler, cc, sanitizer, terminal,
           0, 1, unchanged, early=True, branch=1, store=store)
    if incoming == "other-original":
        changed = normal.replace("let other = ModeState{active: u8(67), staged: u8(203)}",
                                 "let other = ModeState{active: u8(67), staged: u8(121)}")
        after.update(active=121, **{"other.f1": 121})
        native(root / (name + "-distinguish-input"), compiler, cc, sanitizer, changed,
               1, 0, after, branch=2, store=("destination.f0", [(67, 121)]))
    print(f"{name} strict C17/native cursor={normal_cursor} old={stores[-1][0]} "
          f"current={staged} sibling={staged} stores={len(stores)}; "
          f"cursor={return_cursor} Return stores=0")


def main():
    compiler, probe, cc, sanitizer = sys.argv[1:]
    native = runpy.run_path(str(directory.parent / "p2177/run.py"))["positive"]
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name, source, case in cases():
            path = root / (name + ".nl")
            path.write_text(source)
            if case["c17"] == 0 and case["form"] != "residual":
                positive(compiler, probe, cc, sanitizer, path, case)
            elif case["form"] == "residual":
                # The guard that ends the scan bounds the cursor for the subtraction.
                staged = case["staged"]
                for cursor in (15, 21):
                    _, text, _ = scan_case(name, cursor, form="residual")
                    short = int(cursor == 21)
                    values = {"exit_cursor": cursor, "remaining": 36 - cursor, "short": short}
                    values.update({"destination.f0": 67, "destination.f1": staged} if short else
                                  dict(displaced=67, old=67, active=staged, staged=staged))
                    native(root / f"{name}-{cursor}", compiler, cc, sanitizer, text, 1 - short, short,
                           values, early=bool(short), branch=2 - short,
                           store=("destination.f0", [(67, staged)]))
                    print(f"{name} strict C17/native cursor={cursor} short={short}")
            elif case["c17"] == 4:
                ordinary_scan_pair(native, root, compiler, cc, sanitizer, path, source, case)
            else:
                support["negative"](compiler, path, case["check"],
                                    f"[{case['diagnostic']}]".encode())


if __name__ == "__main__":
    main()
