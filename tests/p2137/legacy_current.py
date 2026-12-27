"""Run the frozen regressions with the newly supported Copy call cases."""
import hashlib
from pathlib import Path
import re
import runpy
import sys

import run as copy_call


CASES = {
    "three-formals": (("center", "main"), (
        "call main", "call center 11 23 37", "return center 23", "local 23",
    )),
    "second_level": (("echo", "relay", "third", "main"), (
        "call main", "call third 9", "call relay 9", "call echo 9",
        "return echo 9", "return relay 9", "return third 9",
    )),
    "two_formals": (("echo", "relay", "main"), (
        "call main", "call relay 9", "call echo 9 9", "return echo 9",
        "return relay 9",
    )),
    "nested_actual": (("echo", "relay", "main"), (
        "call main", "call relay 9", "call echo 9", "return echo 9",
        "call echo 9", "return echo 9", "return relay 9",
    )),
    "two_arguments": (("echo", "main"), (
        "call main", "call echo 7 9", "return echo 7",
    )),
    "richer_body": (("echo", "main"), (
        "call main", "call echo 7", "return echo 7",
    )),
}


def check_direct_call(name, compiler, hosts, directory, source):
    functions, events = CASES[name]
    previous = copy_call.RAW
    try:
        for host in hosts:
            work = directory / (name + "-" + Path(host).name)
            work.mkdir()
            if previous:
                copy_call.RAW = Path(previous) / "legacy" / work.name
            copy_call.positive(compiler, host, [], work, source, functions,
                               list(events))
    finally:
        copy_call.RAW = previous
    print(name, "CHECK and strict C17 O0/O2 with real call/result trace")


def check_scoped_ref(name, compiler, host, directory, source):
    """Promote the historical live ref, keeping its frozen source unchanged."""
    expected = {"ref_argument": 7, "ref": 9}[name]
    work = directory / (name + "-current")
    work.mkdir()
    copy_call.run(name + "/check", compiler, "--check", source)
    code = copy_call.run(name + "/c17", compiler, source).stdout
    named = work / "named.c"
    copy_call.run(name + "/named", compiler, "--emit-c17-to", named, source)
    assert code and named.read_bytes() == code
    code = code.decode()

    # The observer below is a test copy; compile production C separately.
    main = re.search(r"(?ms)^static void (nl_fn_\d+)\(void\)\n\{\n(.*?)^\}\n", code)
    formal = re.search(r"(?m)^static void (nl_fn_\d+)\(const uint8_t \*const "
                       r"(nl_local_\d+)\)\n\{\n", code)
    assert main and formal
    body = main[2]
    root = re.search(r"(?m)^    const uint8_t (nl_local_\d+) = "
                     + str(expected) + r";\n", body)
    assert root
    loan = re.search(r"(?m)^        const uint8_t \*const (nl_local_\d+) = &"
                     + root[1] + r";\n", body)
    assert loan
    actual = re.search(r"(?m)^        const uint8_t \*const (nl_actual_\d+_0) = "
                       + loan[1] + r";\n", body)
    assert actual and body.count(formal[1] + "(" + actual[1] + ");") == 1
    assert body.count("    return;\n") == 1

    observed = code.replace(
        "#include <stdint.h>\n", "#include <stdint.h>\n#include <stdlib.h>\n"
        "static unsigned nl_test_calls;\n", 1)
    observed = observed.replace(
        formal[0], formal[0] +
        "    if (*" + formal[2] + " != " + str(expected) + ") abort();\n"
        "    ++nl_test_calls;\n", 1)
    body = body.replace(
        "        " + formal[1] + "(" + actual[1] + ");\n",
        "        if (" + actual[1] + " != &" + root[1] + ") abort();\n"
        "        " + formal[1] + "(" + actual[1] + ");\n", 1)
    body = body.replace("    return;\n",
                        "    if (nl_test_calls != 1) abort();\n    return;\n", 1)
    observed = observed.replace(main[0], main[0].replace(main[2], body), 1)

    for label, text in (("plain", code), ("observed", observed)):
        source_c = work / (label + ".c")
        source_c.write_text(text)
        for optimization in ("-O0", "-O2"):
            binary = work / (label + optimization)
            copy_call.run(name + "/" + label + optimization + "/build", host,
                          "-std=c17", "-pedantic-errors", "-Wall", "-Wextra",
                          "-Werror", optimization, source_c, "-o", binary)
            executed = copy_call.run(name + "/" + label + optimization + "/run",
                                     binary)
            assert not executed.stdout and not executed.stderr
    print(name, "CHECK, exact live ref actual/formal, strict C17 O0/O2 native",
          hashlib.sha256(source.read_bytes()).hexdigest())


def main():
    suite = sys.argv[1]
    scripts = {
        "p1615": (
            "p1615/run.py",
            "e4214211fc7afb5d7285a55c149b7e5989b9cb1676ef41e7c9dd9e9a14fd2458",
        ),
        "nested_u8": (
            "integration/checked_c_nested_u8_test.py",
            "ec0b87314aa97be292fdf8c45bcceb6fa0b4a9ef4a47a4020637d5b7738816e8",
        ),
        "u8_call": (
            "integration/checked_c_u8_call_test.py",
            "42f874c0001df86370ef3b78fe5ed3906a52c758c40bead0a8ff0812ebfe45dd",
        ),
    }
    relative, digest = scripts[suite]
    original = Path(__file__).resolve().parents[1] / relative
    raw = original.read_bytes()
    if hashlib.sha256(raw).hexdigest() != digest:
        raise SystemExit(f"Historical regression runner changed: {relative}")
    text = raw.decode()

    if suite == "p1615":
        before = '        if "emit" in expected:'
        after = (
            '        if name == "three-formals":\n'
            '            assert expected["emit"] == 4\n'
            '            check_direct_call(name, cli, compilers, case, source)\n'
            '            continue\n' + before
        )
    else:
        promoted = (("second_level", "two_formals", "nested_actual", "ref")
                    if suite == "nested_u8" else ("two_arguments", "richer_body", "ref_argument"))
        before = '            result = run([compiler, str(path)])'
        after = (
            f'            if name in {promoted!r}:\n'
            '                assert status == 4 and code == "V1-BACKEND-UNSUPPORTED"\n'
            '                if name in ("ref", "ref_argument"):\n'
            '                    check_scoped_ref(name, compiler, cc, root, path)\n'
            '                else:\n'
            '                    check_direct_call(name, compiler, (cc,), root, path)\n'
            '                continue\n'
            '            if name == "recursion":\n'
            '                # tests/p2557/recursion.py runs its C to the limit.\n'
            '                assert status == 3 and code == "P11-RECURSIVE-ANALYSIS-PRECISION"\n'
            '                run([compiler, "--check", str(path)]).check_returncode()\n'
            '                continue\n'
            '            if name == "noncopy":\n'
            '                # A Domain can now pass through echo. The call of\n'
            '                # lifetime_domain with an argument stays an error.\n'
            '                assert status == 3 and code == "P8-SIGNATURE-PRECISION"\n'
            '                code = "ALLOCATED-SOURCE-PROFILE"\n' + before
        )

    if text.count(before) != 1:
        raise SystemExit(f"Expected exactly one historical case loop: {relative}")
    sys.argv = [str(original), *sys.argv[2:]]
    sys.path.insert(0, str(original.parent))
    scope = {"__file__": str(original), "__name__": "__main__",
             "check_direct_call": check_direct_call,
             "check_scoped_ref": check_scoped_ref}
    if suite == "p1615":
        scope["__name__"] = "p1615_current"
    exec(compile(text.replace(before, after, 1), str(original), "exec"), scope)
    if suite == "p1615":
        scope["observe"] = runpy.run_path(str(original.with_name("current_native.py")))["observe"]
        scope["main"]()


if __name__ == "__main__":
    main()
