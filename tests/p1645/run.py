"""Exercise one registered unary call with a fixed division actual in an IF."""

from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import tempfile


current = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                             "p2186" / "current_native.py"))["observe"]
instrument = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                                "p2177" / "run.py"))["instrument"]

def run(raw, name, command, expected):
    args = list(map(str, command))
    result = subprocess.run(args, capture_output=True, check=False)
    (raw / f"{name}.command").write_text("\n".join(args) + "\n", encoding="utf-8")
    (raw / f"{name}.status").write_text(f"{result.returncode}\n", encoding="ascii")
    (raw / f"{name}.stdout").write_bytes(result.stdout)
    (raw / f"{name}.stderr").write_bytes(result.stderr)
    assert result.returncode == expected, (name, result.returncode, result.stderr)
    return result


def check(cli, source, raw):
    checked = run(raw, "check", [cli, "--check", source], 0)
    assert not checked.stdout and not checked.stderr


def verify_arm_order(c, divisors, direct_actuals, operator=b"/"):
    branches = re.findall(
        rb"    if \(nl_\w+\) \{\n(.*?)"
        rb"    \} else \{\n(.*?)    \}\n",
        c,
        re.DOTALL,
    )
    assert len(branches) == 1
    arms = branches[0]
    token = b" " + operator + b" "
    for arm, expected_divisors, direct in zip(arms, divisors, direct_actuals, strict=True):
        operations = list(re.finditer(
            rb"const size_t (nl_binary_\d+) = [^;\n]+" + re.escape(token) +
            rb"\(\(size_t\)UINTMAX_C\((\d+)\)\);", arm))
        assert tuple(int(op[2]) for op in operations) == expected_divisors
        call, = re.finditer(rb"nl_fn_\d+\((nl_actual_\d+_0)\);", arm)
        actual = re.search(rb"const size_t " + call[1] + rb" = (nl_\w+);",
                           arm[:call.start()])
        assert actual
        if direct:
            assert actual[1] == operations[-1][1] and operations[-1].end() < actual.start()
        else:
            assert actual[1].startswith(b"nl_local_")
            if operations:
                copied = rb"const size_t " + actual[1] + rb" = " + operations[-1][1] + rb";"
                assert re.search(copied, arm[operations[-1].end():actual.start()])


def native_case(cli, source, work, divisors, direct, values, operator=b"/"):
    compilers = (shutil.which("gcc"), shutil.which("clang-23") or shutil.which("clang"))
    assert all(compilers), compilers
    check(cli, source, work)
    emitted = run(work, "stdout-c17", [cli, source], 0)
    assert emitted.stdout and not emitted.stderr
    pristine = work / "pristine.c"
    named = run(work, "named-c17", [cli, "--emit-c17-to", pristine, source], 0)
    assert not named.stdout and not named.stderr
    assert pristine.read_bytes() == emitted.stdout
    verify_arm_order(emitted.stdout, divisors, direct, operator)
    observed = work / "observed.c"
    first, second = map(int, values.splitlines())
    observed.write_bytes(instrument(emitted.stdout, source.read_text(), 0, 0,
                                    {"@0": first, "@1": second}))
    for cc in compilers:
        for level in ("-O0", "-O2"):
            for program in (pristine, observed):
                label = f"{program.stem}-{Path(cc).name}-{level[1:]}"
                binary = work / label
                built = run(work, f"{label}-compile",
                            [cc, "-std=c17", "-pedantic-errors", "-Wall",
                             "-Wextra", "-Werror", level, program, "-o", binary], 0)
                assert not built.stdout and not built.stderr
                executed = run(work, f"{label}-native", [binary], 0)
                assert not executed.stdout and not executed.stderr
    print(f"{source.stem} strict native true={first} false={second}, order and named=PASS")


def native(cli, source_dir, raw):
    cases = (
        ("arm-direct", ((3,), ()), (True, False), b"2\n11\n"),
        ("arm-named-copy", ((3,), ()), (False, False), b"2\n11\n"),
        ("arm-both", ((4, 4), (9,)), (True, True), b"11\n12\n"),
    )
    for name, divisors, direct, values in cases:
        source = source_dir / f"{name}.nl"
        work = raw / name
        work.mkdir()
        native_case(cli, source, work, divisors, direct, values)


def replace_once(text, old, new):
    assert text.count(old) == 1
    return text.replace(old, new)


def fixtures(source_dir):
    direct = (source_dir / "arm-direct.nl").read_text(encoding="utf-8")
    both = (source_dir / "arm-both.nl").read_text(encoding="utf-8")
    call = "trim(available / usize(3))"
    yield "remainder", replace_once(direct, call, "trim(available % usize(3))")
    yield "nested-call", replace_once(direct, call, f"trim({call})")
    pair = replace_once(direct, "fn trim(value: usize)", "fn trim(value: usize, spare: usize)")
    pair = replace_once(pair, call, "trim(available / usize(3), available)")
    yield "two-actuals", replace_once(pair, "trim(carried)", "trim(carried, available)")
    yield "binding-call", replace_once(direct, call, f"let total = {call};\n        total")
    normal_sibling = replace_once(
        both, "reduce(copied / usize(9))", "let quotient = copied / usize(9);\n        reduce(quotient)"
    )
    yield "return-arm", replace_once(
        normal_sibling, "reduce(copied / usize(4))", "return reduce(copied / usize(4));"
    )
    yield "one-normal-arm", replace_once(both, "reduce(copied / usize(4))", "return spare;")


def scope(cli, source_dir, raw):
    for name, text in fixtures(source_dir):
        work = raw / name
        work.mkdir()
        source = work / f"{name}.nl"
        source.write_text(text, encoding="utf-8")
        # P1650 admits only this previous refusal. The original fixture and
        # rejection are frozen in the P1645/P1650 evidence.
        if name == "remainder":
            native_case(cli, source, work, ((3,), ()), (True, False),
                        b"2\n11\n", operator=b"%")
            continue
        if name in ("return-arm", "one-normal-arm"):
            current(cli, work, source, {"small": 11, "large": 12}, returns=1)
        else:
            current(cli, work, source, {"lower": 2, "higher": 11})


def main():
    mode, cli, root, source_dir = sys.argv[1:]
    root = Path(root)
    root.mkdir(parents=True, exist_ok=True)
    raw = Path(tempfile.mkdtemp(dir=root))
    print(f"raw={raw}", flush=True)
    {"native": native, "scope": scope}[mode](Path(cli), Path(source_dir), raw)


if __name__ == "__main__":
    main()
