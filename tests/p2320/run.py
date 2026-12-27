"""Check source-issued Option packages and observe actual C17 calls."""
from hashlib import sha256
import json
from pathlib import Path
import re
import resource
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
FIXTURES = HERE / "fixtures"
SENTINEL = b"/* keep the preceding artifact */\n"


def run(*args):
    return subprocess.run(args, capture_output=True, timeout=45)


def success(*args):
    p = run(*args)
    assert p.returncode == 0 and not p.stderr, (args, p.returncode, p.stdout, p.stderr)
    return p.stdout


def add_trace(code, function, label, kind):
    definition = re.compile(
        rf"^static [^\n]+ nl_fn_{function}\(const [^,\n]+ (nl_local_\d+)\)\n\{{\n",
        re.M,
    )

    def trace(match):
        formal = match[1]
        if kind == "scalar":
            extra = f'    printf("{label} %ju\\n", (uintmax_t){formal});\n'
        else:
            extra = f'    printf("{label} %u", (unsigned){formal}.tag);\n'
            if kind == "option":
                extra += (f'    if ({formal}.tag == 2) '
                          f'printf(" %ju", (uintmax_t){formal}.some);\n')
            extra += "    putchar('\\n');\n"
        return match[0] + extra

    code, count = definition.subn(trace, code)
    assert count == 1, (function, label)
    return code


def instrument(code, functions):
    for function, (label, kind) in zip(functions, (
        ("payload", "scalar"), ("forward", "option"),
        ("match", "tag"), ("arm", "scalar"),
    ), strict=True):
        code = add_trace(code, function, label, kind)
    return ("#include <stdio.h>\n" + code).encode()


def native(root, host, sanitizer, name, code, trace):
    path = root / f"{name}.c"
    path.write_bytes(code)
    for opt in ("-O0", "-O2"):
        binary = root / f"{name}{opt}"
        flags = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", opt]
        if sanitizer != "none":
            flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
        success(host, *flags, path, "-o", binary)
        assert success(binary).decode().splitlines() == trace, (name, opt, trace)


def positive(compiler, probe, host, sanitizer, source, root, expected):
    assert not success(compiler, "--check", source)
    output = root / "named.c"
    output.write_bytes(SENTINEL)
    c = success(compiler, source)
    assert c and not success(compiler, "--emit-c17-to", output, source)
    assert output.read_bytes() == c
    native(root, host, sanitizer, "plain", c, [])
    if "observer_arms" in expected:
        values = expected["native"]
        functions = [int(i) for i in success(
            probe, "observe", source, "payload", "forward", "observe", "witness").split()]
        assert len(functions) == 4 and len(set(functions)) == 4 and all(functions)
        trace = [f"payload {values[0]}"] * expected["payload_calls"]
        trace.extend(f"forward {tag}" + ("" if val is None else f" {val}")
                     for tag, val in expected["constructors"])
        for tag, value in zip(expected["observer_arms"], values, strict=True):
            trace.extend((f"match {tag}", f"arm {value}"))
        native(root, host, sanitizer, "observed", instrument(c.decode(), functions), trace)
        print(source.stem, "strict O0/O2 with calls", trace, flush=True)
    else:
        print(source.stem, "strict O0/O2 with source assertions", flush=True)


def negative(compiler, source, root, expected):
    def rejected(*options):
        p = run(compiler, *options, source)
        assert p.returncode == expected["check"] and not p.stdout, p
        assert f"error(semantic)[{expected['diagnostic']}]".encode() in p.stderr, p

    rejected("--check")
    rejected()
    output = root / "saved.c"
    output.write_bytes(SENTINEL)
    before = output.stat()
    rejected("--emit-c17-to", output)
    after = output.stat()
    assert output.read_bytes() == SENTINEL
    assert (before.st_ino, before.st_mtime_ns) == (after.st_ino, after.st_mtime_ns)
    rejected("--emit-c17-to", root / "absent.c")
    assert set(root.iterdir()) == {output}
    print(source.stem, expected["diagnostic"], "stdout=0 and output preserved", flush=True)


def main(compiler, probe, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    for line in (FIXTURES / "inputs.sha256").read_text().splitlines():
        digest, name = line.split()
        assert sha256((FIXTURES / name).read_bytes()).hexdigest() == digest, name
    oracle = json.loads((FIXTURES / "oracle.json").read_text())
    assert set(oracle) == {p.stem for p in FIXTURES.glob("*.nl")}
    with TemporaryDirectory(prefix="p2320-") as tmp:
        for name, expected in oracle.items():
            root = Path(tmp) / name
            root.mkdir()
            source = FIXTURES / f"{name}.nl"
            if "check" in expected:
                negative(compiler, source, root, expected)
            else:
                positive(compiler, probe, host, sanitizer, source, root, expected)
        root = Path(tmp) / "coexist"
        root.mkdir()
        positive(compiler, probe, host, sanitizer, HERE / "coexist.nl", root, {})


if __name__ == "__main__":
    main(*sys.argv[1:])
