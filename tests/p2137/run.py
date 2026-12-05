"""Exercise the ordinary CLI and trace actual C calls and Copy values."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parent
RAW = os.getenv("P2137_RAW")
FUNCTION = re.compile(
    r"^static (?:void|uint8_t|size_t) nl_fn_(\d+)\(([^)]*)\)\n\{\n(.*?)^}\n",
    re.M | re.S,
)
LOCAL = re.compile(r"^    const (?:uint8_t|size_t) (nl_local_\d+) = [^;]+;$", re.M)
RETURN = re.compile(r"^    return ([^;]+);$", re.M)


def run(label, *args, code=0):
    cmd = list(map(str, args))
    result = subprocess.run(cmd, capture_output=True, timeout=45)
    if RAW:
        path = Path(RAW) / label
        path.parent.mkdir(parents=True, exist_ok=True)
        path.with_suffix(".json").write_text(json.dumps(
            {"argv": cmd, "status": result.returncode}) + "\n")
        path.with_suffix(".stdout").write_bytes(result.stdout)
        path.with_suffix(".stderr").write_bytes(result.stderr)
    assert result.returncode == code, (cmd, result.returncode, result.stderr)
    return result


def trace_code(code, declarations):
    functions = sorted(FUNCTION.findall(code), key=lambda f: int(f[0]))
    assert len(functions) == len(declarations), functions
    # Ordinary unit registration assigns IDs in name order.
    source_names = dict(zip((f[0] for f in functions), sorted(declarations)))

    def trace_function(match):
        function, formals, body = match.groups()
        name = source_names[function]
        parameters = re.findall(r"nl_local_\d+", formals)
        entry = f'    printf("call {name}{" %zu" * len(parameters)}\\n"'
        entry += "".join(f", (size_t){p}" for p in parameters) + ");\n"
        body = RETURN.sub(
            lambda line: f'    printf("return {name} %zu\\n", (size_t)({line[1]}));'
            f"\n{line[0]}", body)
        if name == "main":
            body = LOCAL.sub(
                lambda line: f'{line[0]}\n    printf("local %zu\\n", (size_t){line[1]});',
                body)
        header = match[0][:match.start(3) - match.start()]
        return header + entry + body + "}\n"

    return "#include <stdio.h>\n" + FUNCTION.sub(trace_function, code)


def positive(compiler, host, flags, work, source, names, expected):
    label = source.stem
    run(label + "/check", compiler, "--check", source)
    output = run(label + "/c17", compiler, source).stdout
    generated = work / (label + ".c")
    run(label + "/named", compiler, "--emit-c17-to", generated, source)
    assert generated.read_bytes() == output
    trace = work / (label + "-trace.c")
    trace.write_text(trace_code(output.decode(), names))
    for opt in ("-O0", "-O2"):
        binary = work / "native"
        for input_file in (generated, trace):
            native_label = label + "/" + input_file.stem + opt
            run(native_label + "/build", host, "-std=c17", "-pedantic-errors",
                "-Wall", "-Wextra", "-Werror", opt, *flags, input_file, "-o", binary)
            actual = run(native_label + "/run", binary)
            want = expected if input_file == trace else []
            assert actual.stdout.decode().splitlines() == want, actual.stdout
            assert not actual.stderr


def negative(compiler, work, name, source, check, c17, diagnosis):
    path = work / (name + ".nl")
    path.write_text(source)
    assert not run(name + "/check", compiler, "--check", path, code=check).stdout
    failure = run(name + "/stream", compiler, path, code=c17)
    assert not failure.stdout and diagnosis in failure.stderr, failure
    named = work / "preserved.c"
    sentinel = b"/* existing output */\n"
    named.write_bytes(sentinel)
    before = set(work.iterdir())
    failure = run(name + "/named", compiler, "--emit-c17-to", named, path, code=c17)
    assert not failure.stdout and diagnosis in failure.stderr
    assert named.read_bytes() == sentinel and set(work.iterdir()) == before


def target_probe(host, work, name, source, definitions, diagnosis=None):
    # Change one target property at a time, as in c17_target_model.integration.
    # This checks the generated assertions with synthetic headers.
    header = work / (name + ".h")
    header.write_text("#include <limits.h>\n#include <stdint.h>\n" + definitions)
    output = work / (name + ".o")
    result = run("target/" + name, host, "-std=c17", "-pedantic-errors",
                 "-Wall", "-Wextra", "-Werror", "-include", header,
                 "-c", source, "-o", output, code=1 if diagnosis else 0)
    if diagnosis:
        assert diagnosis in result.stderr and not output.exists(), result
    else:
        assert not result.stderr and output.is_file(), result


def main(compiler, host, sanitizer):
    flags = [] if sanitizer == "none" else [
        "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}",
    ]
    with TemporaryDirectory(prefix="p2137-") as temp:
        work = Path(temp)
        two = ROOT / "two.nl"
        positive(compiler, host, flags, work, two, ("keep_left", "main"), [
            "call main", "local 37", "local 186", "call keep_left 37 186",
            "return keep_left 37", "local 37", "call keep_left 186 37",
            "return keep_left 186", "local 186", "local 37",
        ])
        # The frozen P584 refusal is within the direct Copy call rule.
        historical = ROOT.parent / "p584" / "backend_unsupported.nl"
        positive(compiler, host, flags, work, historical, ("echo", "main"), [
            "call main", "call echo 0 255", "return echo 0",
        ])
        nested = ROOT / "nested.nl"
        positive(compiler, host, flags, work, nested,
                 ("forward", "take_right", "marker", "main"), [
                     "call main", "local 1037", "local 212", "call marker",
                     "return marker 73", "call take_right 17 212",
                     "return take_right 212", "call forward 1037 73 212",
                     "call take_right 212 73", "return take_right 73",
                     "return forward 73", "local 73", "local 73", "local 212",
                 ])
        positive(compiler, host, flags, work, ROOT / "unit_helper.nl",
                 ("observe", "main"), [
                     "call main", "local 4097", "local 154",
                     "call observe 4097 154", "local 154",
                 ])
        wide = work / "wide.nl"
        wide.write_text("""\
fn width() -> usize { usize(4097) }
fn source_tag() -> u8 { u8(83) }
fn preserve(a: usize, b: u8, c: usize, d: u8, e: u8) -> usize {
    let copied = c;
    return copied;
}
fn main() -> unit {
    let tag = u8(111);
    let out = preserve(width(), source_tag(), usize(8193), tag, tag);
    preserve(usize(4), tag, out, source_tag(), u8(19));
    let after = out;
}
""")
        positive(compiler, host, flags, work, wide,
                 ("width", "source_tag", "preserve", "main"), [
                     "call main", "local 111", "call width", "return width 4097",
                     "call source_tag", "return source_tag 83",
                     "call preserve 4097 83 8193 111 111", "return preserve 8193",
                     "local 8193", "call source_tag", "return source_tag 83",
                     "call preserve 4 111 8193 83 19", "return preserve 8193",
                     "local 8193",
                 ])
        smaller_size = ("#if SIZE_MAX == UINTMAX_C(65535)\n"
                        "#undef SIZE_MAX\n#define SIZE_MAX UINTMAX_C(255)\n"
                        "#else\n#undef SIZE_MAX\n"
                        "#define SIZE_MAX UINTMAX_C(65535)\n#endif\n")
        target_probe(host, work, "narrow-usize", work / "wide.c", smaller_size,
                     b"NewLang usize target mismatch")
        target_probe(host, work, "u8-with-other-size-t", work / "two.c", smaller_size)
        target_probe(host, work, "non-octet", work / "two.c",
                     "#undef CHAR_BIT\n#define CHAR_BIT 16\n",
                     b"NewLang C17 requires 8-bit bytes")
        target_probe(host, work, "wide-u8", work / "two.c",
                     "#define uint8_t uint16_t\n",
                     b"NewLang C17 requires exact 8-bit uint8_t")
        source = two.read_text()
        for name, actual, code in (
            ("arity", "west", b"P3-ARITY"),
            ("type", "usize(37), east", b"P3-TYPE-MISMATCH"),
        ):
            negative(compiler, work, name,
                     source.replace("keep_left(west, east)", f"keep_left({actual})"),
                     3, 3, code)
        negative(compiler, work, "shadow", source.replace(
            "    let forward", "    let keep_left = u8(9);\n    let forward"
        ), 3, 3, b"P3-NOT-CALLABLE")
        negative(compiler, work, "conditional", source.replace(
            "    let saved = left;\n    saved",
            "    if (usize(2) < usize(7)) { left } else { right }",
        ), 0, 4, b"V1-BACKEND-UNSUPPORTED")


if __name__ == "__main__":
    main(*sys.argv[1:])
