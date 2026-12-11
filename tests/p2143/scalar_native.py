"""Run strict C17 and observe native values without replacing guest operations."""
import json
import os
from pathlib import Path
import re
import subprocess


def run(label, *args, code=0):
    argv = list(map(str, args))
    result = subprocess.run(argv, capture_output=True, timeout=45)
    if raw := os.getenv("P2137_RAW"):
        path = Path(raw) / label
        path.parent.mkdir(parents=True, exist_ok=True)
        path.with_suffix(".json").write_text(json.dumps(
            {"argv": argv, "status": result.returncode}) + "\n")
        path.with_suffix(".stdout").write_bytes(result.stdout)
        path.with_suffix(".stderr").write_bytes(result.stderr)
    assert result.returncode == code, (argv, result.returncode, result.stderr)
    return result


def target_probe(host, work, name, source, definitions, diagnosis):
    header = work / (name + ".h")
    header.write_text("#include <limits.h>\n#include <stdint.h>\n" + definitions)
    output = work / (name + ".o")
    result = run("target/" + name, host, "-std=c17", "-pedantic-errors",
                 "-Wall", "-Wextra", "-Werror", "-include", header,
                 "-c", source, "-o", output, code=1)
    assert diagnosis in result.stderr and not output.exists(), result


FUNCTION = re.compile(
    rb"^static (void|_Bool|uint8_t|size_t) (nl_fn_(\d+))\(([^)]*)\)\n\{\n(.*?)^}\n",
    re.M | re.S,
)
LOCAL = re.compile(rb"^    const (?:_Bool|uint8_t|size_t) (nl_local_\d+) = [^;]+;$",
                   re.M)
RETURN = re.compile(rb"^    return ([^;]+);$", re.M)
ANY_RETURN = re.compile(rb"^( +)return ([^;]+);$", re.M)
FORMAL = re.compile(rb"nl_local_\d+")


def print_values(label, values, delimiter=b" "):
    return (b'    printf("' + label + (delimiter + b"%zu") * len(values) +
            b'\\n"' + b"".join(b", (size_t)(" + value + b")" for value in values) +
            b");\n")


def observe(code, names):
    functions = sorted(FUNCTION.finditer(code), key=lambda fn: int(fn[3]))
    assert len(functions) == len(names), code
    # Registration orders these ordinary functions by their source name.
    names_by_function = dict(zip((fn[2] for fn in functions),
                                 sorted(name.encode() for name in names)))

    def instrument(fn):
        c_type, name = fn[1], names_by_function[fn[2]]
        entry = print_values(b"call " + name, FORMAL.findall(fn[4]))
        body = fn[5]
        if c_type != b"void":
            def returned(line):
                return (line[1] + b"const " + c_type + b" observed_result = " + line[2] +
                        b";\n" + print_values(b"return " + name, [b"observed_result"]) +
                        line[1] + b"return observed_result;")
            body, count = ANY_RETURN.subn(returned, body)
            assert count, body
        if name == b"main":
            body = LOCAL.sub(lambda line: line[0] + b"\n" +
                             print_values(b"local", [line[1]]).rstrip(b"\n"), body)
        return fn[0][:fn.start(5) - fn.start()] + entry + body + b"}\n"

    return b"#include <stdio.h>\n" + FUNCTION.sub(instrument, code)


def positive(compiler, host, flags, folder, path, names, expected, *, case=None):
    case = case or path.stem
    checked = run(case + "/check", compiler, "--check", path)
    assert not (checked.stdout or checked.stderr), checked
    emitted = run(case + "/c17", compiler, path)
    assert not emitted.stderr, emitted
    c = folder / (case + ".c")
    result = run(case + "/named", compiler, "--emit-c17-to", c, path)
    assert not (result.stderr or result.stdout) and c.read_bytes() == emitted.stdout
    traced = folder / (case + "-trace.c")
    traced.write_bytes(observe(emitted.stdout, names))
    for opt in ("-O0", "-O2"):
        for original in (c, traced):
            label = case + "/" + original.stem + opt
            exe = folder / "native"
            compiled = run(label + "/build", host, "-std=c17", "-pedantic-errors",
                           "-Wall", "-Wextra", "-Werror", opt, *flags, original,
                           "-o", exe)
            assert not (compiled.stdout or compiled.stderr), compiled
            ran = run(label + "/run", exe)
            assert not ran.stderr
            assert ran.stdout.decode().splitlines() == (expected if original == traced else []), ran
    return emitted.stdout


def negative(compiler, folder, path, check_status, status, diagnostic):
    case = path.stem
    check = run(case + "/check", compiler, "--check", path, code=check_status)
    assert not check.stdout
    if check_status:
        assert diagnostic in check.stderr, check
    direct = run(case + "/stdout", compiler, path, code=status)
    assert not direct.stdout and diagnostic in direct.stderr, direct
    output = folder / "preserve.c"
    output.write_bytes(b"/* previous complete output */\n")
    absent = folder / "absent.c"
    before, entries = output.stat(), set(folder.iterdir())
    for destination in (output, absent):
        rejected = run(case + "/" + destination.stem, compiler, "--emit-c17-to",
                       destination, path, code=status)
        assert not rejected.stdout and diagnostic in rejected.stderr, rejected
    after = output.stat()
    assert (after.st_dev, after.st_ino, after.st_mtime_ns) == (
        before.st_dev, before.st_ino, before.st_mtime_ns)
    assert output.read_bytes() == b"/* previous complete output */\n"
    assert set(folder.iterdir()) == entries
