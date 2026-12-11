"""Check the unary Bool quantity selector and its strict native output."""

from functools import partial
from itertools import chain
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
CURRENT = {
    "local-numerator": (11, 19, 0),
    "mixed-arm-operators": (6, 16, 0),
    "aliased-remainder": (6, 3, 0),
    "arm-local-remainder": (6, 3, 0),
    "aliased-numerator": (15, 11, 0),
    "arm-local-numerator": (15, 11, 0),
    "joined-alias": (13, 10, 0),
    "joined-different-numerator": (13, 10, 0),
    "joined-arm-local": (13, 10, 0),
    "joined-extra-root-item": (13, 10, 0),
    "joined-terminating-first-arm": (97, 10, 1),
    "joined-call-initializer": (13, 19, 0),
}

def run(raw, name, command, expected):
    args = list(map(str, command))
    result = subprocess.run(args, capture_output=True, check=False)
    (raw / f"{name}.command").write_text("\n".join(args) + "\n", encoding="utf-8")
    (raw / f"{name}.status").write_text(f"{result.returncode}\n", encoding="ascii")
    (raw / f"{name}.stdout").write_bytes(result.stdout)
    (raw / f"{name}.stderr").write_bytes(result.stderr)
    assert result.returncode == expected, (name, result.returncode, result.stderr)
    return result


def verify_actuals(c, discard):
    helper = re.search(rb"^static size_t (nl_fn_\d+)\(const _Bool (nl_local_\d+)\)\n\{",
                       c, re.M)
    entry = re.search(rb"^static void nl_fn_\d+\(void\)\n\{\n", c, re.M)
    assert helper and entry and helper.end() < entry.start()
    assert b"if (" + helper[2] + b") {" in c[helper.end():entry.start()]
    main = c[entry.end():]
    flags = re.findall(rb"^    const _Bool (nl_local_\d+) = ", main, re.M)
    actuals = re.findall(rb"^    const _Bool (nl_actual_\d+_0) = (nl_local_\d+);$",
                         main, re.M)
    calls = re.findall(rb"^    const size_t (nl_call_\d+) = " + helper[1] +
                       rb"\((nl_actual_\d+_0)\);$", main, re.M)
    assert len(calls) == len(actuals) == len(flags) == 2
    assert [arg for _, arg in calls] == [actual for actual, _ in actuals]
    assert [source for _, source in actuals] == flags
    if discard:
        assert all(b"(void)" + value + b";" in main for value, _ in calls)


def native(cli, source, raw, *, discard=False, fixed=None, values=None):
    c = run(raw, "stdout-c17", [cli, source], 0)
    assert c.stdout and not c.stderr
    pristine = raw / "pristine.c"
    named = run(raw, "named-c17", [cli, "--emit-c17-to", pristine, source], 0)
    assert not named.stdout and not named.stderr and pristine.read_bytes() == c.stdout
    verify_actuals(c.stdout, discard)
    if fixed:
        number, operator, divisors = fixed
        if number is None:
            numerator = re.search(rb"size_t (nl_local_\d+) = (nl_if_value_\d+_\d+);",
                                  c.stdout)
            assert numerator
            first_join = c.stdout[:numerator.start()]
            assert first_join.count(numerator[2] + b" = ") == 2
        else:
            numerator = re.search(
                rb"size_t (nl_local_\d+) = \(\(size_t\)UINTMAX_C\(" + number + rb"\)\);",
                c.stdout,
            )
        assert numerator
        if isinstance(operator, bytes):
            operator = (operator,) * len(divisors)
        actual = re.findall(
            numerator[1] + rb" ([/%]) \(\(size_t\)UINTMAX_C\((\d+)\)\);",
            c.stdout,
        )
        assert actual == list(zip(operator, divisors, strict=True))
    observed = raw / "observed.c"
    compilers = (shutil.which("gcc"), shutil.which("clang-23") or shutil.which("clang"))
    assert all(compilers), compilers
    if values is None:
        values = b"23\n41\n" if discard else b"11\n19\n"
    first, second = map(int, values.splitlines())
    observed.write_bytes(instrument(c.stdout, source.read_text(), 0, 0,
                                    {"@0": first, "@1": second}))
    for compiler in compilers:
        for opt in ("O0", "O2"):
            for unit in (pristine, observed):
                label = f"{Path(compiler).name}-{opt}-{unit.stem}"
                binary = raw / label
                run(raw, label + "-compile", [
                    compiler, "-std=c17", "-pedantic-errors", "-Wall", "-Wextra",
                    "-Werror", "-" + opt, unit, "-o", binary,
                ], 0)
                result = run(raw, label + "-native", [binary], 0)
                assert not result.stdout and not result.stderr, label
    print(f"{raw.name} strict native {first} then {second}; named C17 identical")


def state(path):
    stat = path.stat()
    return (stat.st_dev, stat.st_ino, stat.st_size,
            stat.st_mtime_ns, stat.st_ctime_ns)


def scope(cli, source, raw):
    first, second, returns = CURRENT[raw.name]
    current(cli, raw, source, {"first": first, "second": second}, returns)


def fixtures(selection, discard, local, remainder):
    before, original = selection.split("\n\n", 1)
    body = before.replace("let amount = if", "if").replace("};\n    amount", "}")
    yield "let-copy", selection, native
    yield "direct-tail", f"{body}\n\n{original}", native
    yield "discard", discard, partial(native, discard=True)
    yield "local-numerator", selection.replace(
        "        usize(11)", "        let numerator = usize(77);\n        numerator / usize(7)"
    ), scope
    local_division = partial(native, fixed=(b"95", b"/", [b"6", b"8"]), values=b"15\n11\n")
    yield "local-numerator-let", local, local_division
    yield "local-numerator-discard", local.replace("let first = ", "").replace(
        "let second = ", ""
    ), partial(local_division, discard=True)
    yield "local-remainder", local.replace(" / ", " % "), partial(
        native, fixed=(b"95", b"%", [b"6", b"8"]), values=b"5\n7\n"
    )
    local_remainder = partial(native, fixed=(b"83", b"%", [b"7", b"5"]), values=b"6\n3\n")
    yield "local-remainder-let", remainder, local_remainder
    yield "local-remainder-discard", remainder.replace("let first = ", "").replace(
        "let second = ", ""
    ), partial(local_remainder, discard=True)
    yield "mixed-arm-operators", remainder.replace("stock % usize(5)", "stock / usize(5)"), scope
    yield "aliased-remainder", remainder.replace(
        "    if (flag)", "    let alias = stock;\n    if (flag)"
    ).replace("stock %", "alias %"), scope
    yield "arm-local-remainder", remainder.replace(
        "    let stock = usize(83);\n", ""
    ).replace("        stock %", "        let stock = usize(83);\n        stock %"), scope
    yield "aliased-numerator", local.replace(
        "    if (flag)", "    let alias = stock;\n    if (flag)"
    ).replace("stock /", "alias /"), scope
    yield "arm-local-numerator", local.replace(
        "    let stock = usize(95);\n", ""
    ).replace("        stock /", "        let stock = usize(95);\n        stock /"), scope


def joined_fixtures(divide, remainder):
    for name, text, op, values in (
        ("joined-divide", divide, b"/", b"13\n10\n"),
        ("joined-remainder", remainder, b"%", b"6\n4\n"),
    ):
        observer = partial(native, fixed=(None, op, [b"7", b"5"]), values=values)
        yield name, text, observer
        yield name + "-discard", text.replace("let first = ", "").replace(
            "let second = ", ""
        ), partial(observer, discard=True)
    for name, text, operators, values in (
        ("joined-mixed-arms", divide.replace("stock / usize(5)", "stock % usize(5)"),
         (b"/", b"%"), b"13\n4\n"),
        ("joined-reverse-mixed-arms", remainder.replace("stock % usize(5)", "stock / usize(5)"),
         (b"%", b"/"), b"6\n10\n"),
    ):
        observer = partial(native, fixed=(None, operators, [b"7", b"5"]), values=values)
        yield name, text, observer
        yield name + "-discard", text.replace("let first = ", "").replace(
            "let second = ", ""
        ), partial(observer, discard=True)
    yield "joined-alias", divide.replace(
        "    };", "    };\n    let alias = stock;", 1
    ).replace("stock /", "alias /"), scope
    yield "joined-different-numerator", divide.replace(
        "    };", "    };\n    let other = usize(54);", 1
    ).replace("stock / usize(5)", "other / usize(5)"), scope
    yield "joined-arm-local", divide.replace(
        "        stock / usize(5)", "        let local = stock;\n        local / usize(5)"
    ), scope
    yield "joined-extra-root-item", divide.replace(
        "    };", "    };\n    let spacer = usize(3);", 1
    ), scope
    yield "joined-terminating-first-arm", divide.replace(
        "        usize(97)", "        return usize(97);", 1
    ), scope
    prefix = divide.index("    if (flag) {", divide.index("    };"))
    yield "joined-call-initializer", (
        "fn provide(value: usize) -> usize { value }\n\n"
        + divide[:divide.index("    let stock")] + "    let stock = provide(usize(97));\n"
        + divide[prefix:]
    ), scope


def main():
    cli, root, selection, discard, local, remainder, joined_divide, joined_remainder = map(
        Path, sys.argv[1:]
    )
    root.mkdir(parents=True, exist_ok=True)
    raw = Path(tempfile.mkdtemp(dir=root))
    print(f"raw={raw}", flush=True)
    cases = []
    regular = fixtures(
        *(path.read_text(encoding="utf-8") for path in (selection, discard, local, remainder))
    )
    joined = joined_fixtures(
        joined_divide.read_text(encoding="utf-8"), joined_remainder.read_text(encoding="utf-8")
    )
    for name, text, verify in chain(regular, joined):
        work = raw / name
        work.mkdir()
        source = work / "source.nl"
        source.write_text(text, encoding="utf-8")
        cases.append((source, work, verify))
    for source, work, verify in cases:
        check = run(work, "check", [cli, "--check", source], 0)
        assert not check.stdout and not check.stderr
        verify(cli, source, work)


if __name__ == "__main__":
    main()
