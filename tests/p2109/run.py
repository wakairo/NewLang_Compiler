"""Run the actual scan exit through the guarded original field update."""

import hashlib
import json
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

from cases import case as scan_case, cases


directory = Path(__file__).resolve().parent


def observe(code, evidence, case, support):
    require = support["require"]
    result = re.search(r"NL_SCALAR_RESULT\((nl_local_\d+)\);", code)
    guard = re.search(
        r"^    const _Bool (nl_local_\d+) = \((nl_less_left_\d+) < (nl_less_right_\d+)\);$",
        code, re.M,
    )
    require(result is not None and guard is not None and result.end() < guard.start(),
            "the actual scan exits before evaluating the ordered guard")
    condition, bound, cursor = guard.groups()
    quantities = dict(re.findall(
        r"const size_t (nl_(?:local|less_left|less_right)_\d+) = ([^\n;]+);",
        code[:guard.start()],
    ))
    require(quantities.get(quantities.get(cursor)) == result[1],
            "the right operand is the actual scan result's Copy")
    if case["form"] != "literal":
        origin = quantities.get(quantities.get(bound))
        if case["form"] == "copy-bound":
            origin = quantities.get(origin)
        require(origin is not None and re.fullmatch(
            r"\(nl_local_\d+ - nl_local_\d+\)", origin
        ), "the left operand comes from the checked layout difference")

    trace = case["trace"]
    check = (
        f"\n    assert(scan_exits == 1 && {bound} == {case['threshold']} && "
        f"{cursor} == {trace[-1]} && {condition} == {int(case['short'])});"
    )
    code = code[:guard.end()] + check + code[guard.end():]
    index = case["field_index"]
    initial = [61, 212] if index == 0 else [212, 61]
    current = initial.copy()
    current[index] = 149
    code = support["passive"](code, evidence, {
        "normal_arm": 1, "taken": int(not case["short"]), "index": index,
        "initial": initial, "normal_post": current, "old": 61, "terminal_store": None,
    }, condition)

    expected = ", ".join(map(str, trace))
    return f"""#include <assert.h>
#include <stddef.h>
#include <stdint.h>
static const size_t scan_trace[] = {{ {expected} }};
static size_t scan_phases, scan_exits;

static void scan_phase(size_t cursor, uint8_t first, uint8_t second)
{{
    assert(first == {initial[0]} && second == {initial[1]});
    assert(!scan_exits && scan_phases < sizeof(scan_trace) / sizeof(*scan_trace)
           && cursor == scan_trace[scan_phases]);
    ++scan_phases;
}}

static void scan_exit(size_t cursor)
{{
    assert(!scan_exits && scan_phases == sizeof(scan_trace) / sizeof(*scan_trace)
           && cursor == {trace[-1]});
    ++scan_exits;
}}

#define NL_SCALAR_PHASE(v) scan_phase((v), *observer_0, *observer_1)
#define NL_SCALAR_RESULT(v) scan_exit((v))
""" + code


def positive(compiler, probe, cc, sanitizer, path, case, support):
    require, run = support["require"], support["run"]
    checked = run([compiler, "--check", path])
    require(checked.returncode == 0 and not checked.stdout and not checked.stderr, checked)
    emitted = run([compiler, path])
    require(emitted.returncode == 0 and emitted.stdout and not emitted.stderr, emitted)
    named = path.with_suffix(".named.c")
    named.write_bytes(b"prior complete C17\n")
    stored = run([compiler, "--emit-c17-to", named, path])
    require(stored.returncode == 0 and not stored.stdout and not stored.stderr
            and named.read_bytes() == emitted.stdout, stored)
    owned = run([probe, path])
    require(owned.returncode == 0 and not owned.stderr, owned)
    evidence = json.loads(owned.stdout)
    shapes = [[event["change"] for event in stream["events"]]
              for stream in evidence["streams"]]
    require(shapes == [[], [True], [True]], "zero terminal, one real and one replayed Change")
    code = emitted.stdout.decode()
    observed = observe(code, evidence, case, support)
    for name, variant in (("pristine", code), ("observed", observed)):
        c_file = path.with_suffix(f".{name}.c")
        c_file.write_text(variant)
        binary = c_file.with_suffix(".exe")
        for opt in ("-O0", "-O2"):
            flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", opt]
            if sanitizer != "none":
                flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                          "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
            build = run([cc, *flags, c_file, "-o", binary])
            require(build.returncode == 0, build)
            executed = run([binary])
            require(executed.returncode == 0 and not executed.stdout and not executed.stderr,
                    executed)
    return {"case": path.stem, "trace": case["trace"], "threshold": case["threshold"],
            "changes": int(not case["short"]), "native": 4,
            "c_sha256": hashlib.sha256(emitted.stdout).hexdigest(), "owned": evidence}


def main():
    compiler, probe, cc, sanitizer = sys.argv[1:]
    support = runpy.run_path(str(directory.parent / "p2095/run.py"))
    native = runpy.run_path(str(directory.parent / "p2177/run.py"))["positive"]
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name, source, case in cases():
            path = root / f"{name}.nl"
            path.write_text(source)
            if case["after"] == 0 and case["form"] != "residual":
                row = positive(compiler, probe, cc, sanitizer, path, case, support)
                print(json.dumps(row, sort_keys=True))
            elif case["after"] == 4:
                # Keep the old source and its C17 outcome in cases.py. Observe
                # the generic loop lowering with both outcomes of its guard.
                stores = [(61, 149)]
                if name == "extra-write":
                    stores.append((149, 149))
                after = dict(exit_cursor=11, last_start=14, short=0,
                             displaced=stores[-1][0], old=stores[-1][0],
                             current=149, sibling=212)
                native(root / name, compiler, cc, sanitizer, source,
                       len(stores), 0, after, branch=2, store=("tag.f0", stores))
                _, short, _ = scan_case(name, 17, case["form"])
                unchanged = {"tag.f0": 61, "tag.f1": 212, "exit_cursor": 17,
                             "last_start": 14, "short": 1}
                native(root / (name + "-short"), compiler, cc, sanitizer, short, 0, 1,
                       unchanged, early=True, branch=1, store=("tag.f0", stores))
                print(f"{name} strict C17/native old={after['old']} current=149 "
                      f"sibling=212 stores={len(stores)}; short stores=0")
            elif case["form"] == "residual":
                # The guard that ends the scan bounds the cursor for the subtraction.
                cursor, short = case["trace"][-1], int(case["short"])
                values = {"exit_cursor": cursor, "remaining": 30 - cursor, "short": short}
                values.update({"tag.f0": 61, "tag.f1": 212} if short else
                              dict(displaced=61, old=61, current=149, sibling=212))
                native(root / name, compiler, cc, sanitizer, source, 1 - short, short, values,
                       early=bool(short), branch=2 - short, store=("tag.f0", [(61, 149)]))
                print(f"{name} strict C17/native cursor={cursor} short={short}")
            else:
                support["negative"](compiler, path, case["check"],
                                    f"[{case['diagnostic']}]".encode())


if __name__ == "__main__":
    main()
