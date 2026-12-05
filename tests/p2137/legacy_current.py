"""Run the frozen regressions with the newly supported Copy call cases."""
import hashlib
from pathlib import Path
import sys

import run as copy_call


CASES = {
    "three-formals": (("center", "main"), (
        "call main", "call center 11 23 37", "return center 23", "local 23",
    )),
    "inline-actual": (("retain_tag", "main"), (
        "call main", "call retain_tag 239",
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


def main():
    suite = sys.argv[1]
    scripts = {
        "p1615": (
            "p1615/run.py",
            "e4214211fc7afb5d7285a55c149b7e5989b9cb1676ef41e7c9dd9e9a14fd2458",
        ),
        "p1900": (
            "p1900/run.py",
            "c2aaecea86c6e5aca1ef37da522a0b7ae3c1a6fd83fd2ee568777d9a58a3cba9",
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
    elif suite == "p1900":
        before = '        for name in ("inline-actual", "nested-helper-body"):'
        after = (
            '        check_direct_call("inline-actual", compiler, (cc,), root,\n'
            '                          here / "source" / "inline-actual.nl")\n'
            '        for name in ("nested-helper-body",):'
        )
    else:
        promoted = (("second_level", "two_formals", "nested_actual")
                    if suite == "nested_u8" else ("two_arguments",))
        before = '            result = run([compiler, str(path)])'
        after = (
            f'            if name in {promoted!r}:\n'
            '                assert status == 4 and code == "V1-BACKEND-UNSUPPORTED"\n'
            '                check_direct_call(name, compiler, (cc,), root, path)\n'
            '                continue\n' + before
        )

    if text.count(before) != 1:
        raise SystemExit(f"Expected exactly one historical case loop: {relative}")
    sys.argv = [str(original), *sys.argv[2:]]
    sys.path.insert(0, str(original.parent))
    exec(compile(text.replace(before, after, 1), str(original), "exec"),
         {"__file__": str(original), "__name__": "__main__",
          "check_direct_call": check_direct_call})


if __name__ == "__main__":
    main()
