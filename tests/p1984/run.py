"""A zero-argument u8 helper returns a live field Copy of its own record."""

from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory


CALLER = """
fn main() -> unit {
    let report = read_local();
    let consumed = report;
    return unit;
}
"""
LOCAL = rb"(nl_local_\d+)"


def one(pattern, text):
    matches = list(re.finditer(pattern, text, re.M))
    assert len(matches) == 1, (pattern, len(matches))
    return matches[0]


def constructed(body):
    """The construction of the one record: its match, and the local that holds it."""
    record = one(rb"^    const (nl_type_\d+) (nl_(?:local|product)_\d+) = \{ ([^}]+)\};$", body)
    if record[2].startswith(b"nl_local_"):
        return record, record[2]
    # The ordinary body constructs a temporary, and then binds it.
    held = one(rb"^    const " + record[1] + rb" " + LOCAL + rb" = " + record[2] + rb";$", body)
    assert record.end() + 1 == held.start()
    return record, held[1]


def observe(code, target_index, target_value, sibling_value, initializers, aliases):
    call = one(rb"^    const uint8_t (nl_call_\d+) = (nl_fn_\d+)\(\);$", code)
    capture = one(rb"^    const uint8_t " + LOCAL + rb" = " + call[1] + rb";$", code)
    consumed = one(rb"^    const uint8_t " + LOCAL + rb" = " + capture[1] + rb";$", code)
    assert call.start() < capture.start() < consumed.start()
    assert code.count(call[2] + b"(") == 3  # prototype, one definition, one call

    callee = one(rb"^static uint8_t " + call[2] + rb"\(void\)\n\{\n((?s:.*?))^}\n", code)
    body = callee[1]
    record, holder = constructed(body)
    expected = b"".join(f".f{i} = {value}, ".encode() for i, value in initializers)
    assert record[3] == expected
    def field(index):
        return holder + f".f{index}".encode()

    sibling = one(rb"^    const uint8_t " + LOCAL + rb" = " + re.escape(field(1 - target_index)) + rb";$", body)
    returned = one(rb"^    return ([^;]+);$", body)
    assert record.start() < sibling.start() < returned.start()
    result = returned[1]
    for _ in range(aliases):
        source = one(rb"^    const uint8_t " + result + rb" = ([^;]+);$", body)
        assert record.start() < source.start() < returned.start()
        result = source[1]
    assert result == field(target_index)

    def trace(label, names):
        spec = b",".join(b"%u" for _ in names)
        args = b", ".join(b"(unsigned)" + name for name in names)
        return b'    printf("' + label + b"," + spec + b'\\n", ' + args + b");\n"

    insertions = (
        (callee.start(1) + returned.start(), trace(b"helper", (returned[1], sibling[1]))),
        (consumed.end() + 1, trace(b"caller", (capture[1], consumed[1]))),
    )
    for position, data in sorted(insertions, reverse=True):
        code = code[:position] + data + code[position:]
    values = f"helper,{target_value},{sibling_value}\ncaller,{target_value},{target_value}\n"
    return b"#include <stdio.h>\n" + code, values.encode()


def invoke(*argv):
    return subprocess.run(argv, capture_output=True, timeout=45)


def emit(compiler, folder, source, accepted):
    path, previous, absent = (folder / name for name in ("input.nl", "existing.c", "absent.c"))
    path.write_text(source)
    previous.write_bytes(b"/* existing complete output */\n")
    before = previous.stat()
    checked = invoke(compiler, "--check", path)
    assert checked.returncode == 0 and not (checked.stdout or checked.stderr), checked
    result = invoke(compiler, path)
    status = 0 if accepted else 4
    assert result.returncode == status, result
    for output in (previous, absent):
        named = invoke(compiler, "--emit-c17-to", output, path)
        assert named.returncode == status and not named.stdout, named
        if accepted:
            assert not named.stderr and output.read_bytes() == result.stdout
        else:
            assert b"V1-BACKEND-UNSUPPORTED" in named.stderr
            after = previous.stat()
            assert (after.st_ino, after.st_mtime_ns, after.st_ctime_ns) == (
                before.st_ino, before.st_mtime_ns, before.st_ctime_ns
            )
            assert previous.read_bytes() == b"/* existing complete output */\n"
            assert set(folder.iterdir()) == {path, previous}
    if accepted:
        assert result.stdout and not result.stderr
        assert set(folder.iterdir()) == {path, previous, absent}
    else:
        assert not result.stdout and b"V1-BACKEND-UNSUPPORTED" in result.stderr
    return result.stdout


def native(folder, host, sanitizer, code, stdout):
    source = folder / "reference.c"
    executable = folder / "reference"
    source.write_bytes(code)
    flags = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-O2"]
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer"))
        if sanitizer == "address":
            flags.extend(("-fno-pie", "-no-pie"))
    built = invoke(host, *flags, source, "-o", executable)
    assert built.returncode == 0 and not (built.stdout or built.stderr), built
    run = invoke(executable)
    assert run.returncode == 0 and run.stdout == stdout and not run.stderr, run


def sample(reverse, target, form):
    names = ("marker", "level") if reverse else ("level", "marker")
    actuals = ("marker", "level") if form != "named-return" else ("level", "marker")
    values = {"level": 58, "marker": 197}
    declarations = ", ".join(f"{name}: u8" for name in names)
    initializer = ", ".join(f"{name}: u8({values[name]})" for name in actuals)
    sibling = names[1 - names.index(target)]
    original = f"let original = ReportFrame{{{initializer}}};"
    prefix = (f"struct ReportFrame {{ {declarations} }}\n\n"
              f"fn read_local() -> u8 {{\n    {original}\n"
              f"    let nearby = original@{sibling};\n")
    if form == "direct-return":
        suffix = f"    return original@{target};\n"
        aliases = 0
    elif form == "named-return":
        suffix = (f"    let selected = original@{target};\n"
                  "    let relayed = selected;\n    return relayed;\n")
        aliases = 2
    else:
        suffix = f"    let selected = original@{target};\n    selected\n"
        aliases = 1
    oracle = (names.index(target), values[target], values[sibling],
              [(names.index(name), values[name]) for name in actuals], aliases)
    return prefix + suffix + "}\n" + CALLER, oracle, original


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        for index, shape in enumerate(((False, "level", "tail"),
                                       (True, "marker", "named-return"),
                                       (False, "marker", "direct-return"),
                                       (True, "level", "tail"))):
            source, oracle, _ = sample(*shape)
            folder = root / f"positive-{index}"
            folder.mkdir()
            code = emit(compiler, folder, source, True)
            native(folder, host, sanitizer, code, b"")
            observed, values = observe(code, *oracle)
            native(folder, host, sanitizer, observed, values)
        source, _, original = sample(False, "level", "direct-return")
        others = (
            source.replace("return original@level;", "return u8(58);"),
            source.replace(original, original + "\n    " + original.replace("original", "another")),
        )
        for index, other in enumerate(others):
            folder = root / f"ordinary-{index}"
            folder.mkdir()
            native(folder, host, sanitizer, emit(compiler, folder, other, True), b"")


if __name__ == "__main__":
    main(*sys.argv[1:])
