"""Many calls of one function have one checked body, and each call still computes its own value (#2567).

usage: values.py NEWLANGC

values.json has the programs of the older suites, as a file or as a source. A program is refused with the given code,
or its C, as it is and with prints added, runs under GCC and Clang. The prints show the calls in order with what a ref
lends, the conditions of the ifs in order and the scalars that main binds."""
import json
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]
TESTS = Path(__file__).resolve().parents[1]
FUNCTION = re.compile(r"static \w+ nl_(?:qty_)?fn_(\d+)\((.*)\)")
LOCAL = re.compile(r"    (?:const )?(struct \{.*\}|\w+)( \*const)? (nl_local_\d+) = .*;")
SCALARS = ("size_t", "_Bool", "uint8_t")
BRANCH = re.compile(r" +if \((nl_\w+)\) \{")


def run(*command, status=0):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, timeout=120)
    assert done.returncode == status, (command, done.returncode, done.stderr[:1000])
    return done


def show(label, *names):
    return f'printf("{label}{" %zu" * len(names)}\\n"{"".join(f", (size_t){name}" for name in names)});'


def bindings(source):
    """The names that the block of main itself binds."""
    names, depth = [], 0
    for token in re.findall(r"[{}]|let \w+", source[re.search(r"fn main\(\)[^{]*", source).end():]):
        depth += {"{": 1, "}": -1}.get(token, 0)
        if not depth:
            return names
        if depth == 1 and token != "}":
            names += [token[4:]] if token != "{" else []


def with_prints(code, source):
    """The functions of the C have numbers in the order of their names."""
    names = sorted(re.findall(r"\bfn (\w+)", source))
    numbers = sorted({int(number) for number in re.findall(r"^static \w+ nl_(?:qty_)?fn_(\d+)\(", code, re.M)})
    assert len(names) == len(numbers), (names, numbers)
    names = dict(zip(numbers, names))
    bound = bindings(source)
    result, current = ["#include <stdio.h>"], None
    for line in code.splitlines():
        if branch := BRANCH.fullmatch(line):
            result.append(show("if", branch[1]))
        result.append(line)
        if function := FUNCTION.fullmatch(line):
            current = names[int(function[1])]
            arguments = [] if function[2] == "void" else [
                ("*" if "*" in a else "") + a.split()[-1] for a in function[2].split(", ")]
        elif line == "{" and current and current != "main":
            result.append(show("call " + current, *arguments))
        elif line == "}":
            current = None
        elif current == "main" and (local := LOCAL.fullmatch(line)):
            name = bound.pop(0)
            if local[1] in SCALARS and not local[2]:
                result.append(show("let " + name, local[3]))
    assert not bound, bound
    return "\n".join(result) + "\n"


def check(name, expected, directory):
    source = TESTS / name
    if "source" in expected:
        source = directory / "program.nl"
        source.write_text(expected["source"])
    output = directory / "program.c"
    if "refused" in expected:
        output.write_text("kept")
        assert f"[{expected['refused']}]" in run(newlangc, "--check", source, status=3).stderr
        assert f"[{expected['refused']}]" in run(newlangc, "--emit-c17-to", output, source, status=3).stderr
        assert output.read_text() == "kept"
        return
    assert not run(newlangc, "--check", source).stderr
    run(newlangc, "--emit-c17-to", output, source)
    observed = directory / "observed.c"
    observed.write_text(with_prints(output.read_text(), source.read_text()))
    for number, compiler in enumerate(("gcc", "clang")):
        compiler = shutil.which(compiler)
        assert compiler
        for text in (output, observed):
            program = directory / f"{text.stem}{number}"
            run(compiler, "-std=c17", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror", text, "-o", program)
            printed = run(program).stdout.splitlines()
            if text == output:
                assert not printed
                continue
            calls = [line[5:] for line in printed if line.startswith("call ")]
            conditions = [int(line[3:]) for line in printed if line.startswith("if ")]
            values = {line.split()[1]: int(line.split()[2]) for line in printed if line.startswith("let ")}
            assert calls == expected["calls"], calls
            assert conditions == expected["conditions"], conditions
            assert expected["values"].items() <= values.items(), values


def main():
    failures = []
    programs = json.loads(Path(__file__).with_name("values.json").read_text())
    with tempfile.TemporaryDirectory() as root, ThreadPoolExecutor(4) as pool:
        def one(item):
            number, (name, expected) = item
            directory = Path(root) / str(number)
            directory.mkdir()
            try:
                check(name, expected, directory)
            except AssertionError as error:
                failures.append(f"{name}: {error}")
        list(pool.map(one, enumerate(programs.items())))
    print("\n".join(failures) or f"{len(programs)} programs")
    return bool(failures)


sys.exit(main())
