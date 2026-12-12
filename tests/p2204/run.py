"""Measure source-issued Result control and actual C17 caller behavior."""
import hashlib
from pathlib import Path
import re
import subprocess
import sys
import tempfile


compiler, probe, rollback, cc, sanitizer, *optimization = sys.argv[1:]
here = Path(__file__).resolve().parent
u8 = (here / "u8-ok.nl").read_text()
wide = (here / "usize-err.nl").read_text()
rewrapped = (here / "direct-result-err.nl").read_text()
known = (here / "known-ok.nl").read_text()
sentinel = b"preserve this named output\n"


def run(*command):
    return subprocess.run(command, capture_output=True)


def success(*command):
    result = run(*command)
    assert result.returncode == 0 and not result.stderr, (command, result)
    return result.stdout


def with_body(c, function, change):
    pattern = rf"(^static [^\n]+ nl_fn_{function}\([^\n]*\)\n\{{\n)(.*?)(^\}}\n)"
    altered, count = re.subn(
        pattern, lambda m: m[1] + change(m[2]) + m[3], c, flags=re.M | re.S
    )
    assert count == 1, function
    return altered


def instrument(c, caller, ack, producer, received, observations):
    c = with_body(c, ack, lambda body: '    puts("ack");\n' + body)
    c = with_body(c, producer, lambda body: '    puts("producer");\n' + body)

    def observe(body):
        needle = f"    (void)nl_local_{received};\n"
        assert body.count(needle) == 1
        name = f"nl_local_{received}"
        body = body.replace(
            needle, needle +
            f'    printf("received %u %ju\\n", (unsigned){name}.tag, '
            f'(uintmax_t)({name}.tag == 1 ? {name}.ok : {name}.err));\n'
        )
        remaining = body
        chunks = []
        for tag, symbol in observations:
            name = f"nl_local_{symbol}"
            needle = f"        (void){name};\n"
            prefix, found, remaining = remaining.partition(needle)
            assert found, (tag, symbol, body)
            chunks.append(prefix + found +
                          f'        printf("caller {tag} %ju\\n", (uintmax_t){name});\n')
        return "".join(chunks) + remaining

    return '#include <stdio.h>\n' + with_body(c, caller, observe)


def positive(root, name, text, tag, payload):
    source = root / f"{name}.nl"
    source.write_text(text)
    assert not success(compiler, "--check", source)
    c = success(compiler, source)
    ids = list(map(int, success(probe, source).split()))
    assert len(ids) == 8
    caller, ack, producer, received, first, first_value, second, second_value = ids
    assert {first, second} == {1, 2}
    output = root / "output.c"
    output.write_bytes(sentinel)
    assert not success(compiler, "--emit-c17-to", output, source)
    assert output.read_bytes() == c
    observed = root / "observed.c"
    observed.write_text(instrument(
        c.decode(), caller, ack, producer, received,
        [(first, first_value), (second, second_value)]
    ))
    expected = (b"producer\n" + (b"ack\n" if tag == 1 else b"") +
                f"received {tag} {payload}\ncaller {tag} {payload}\n".encode())
    flags = [
        cc, "-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror",
        optimization[0] if optimization else "-O2", "-DNDEBUG",
    ]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                  "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
    binary = root / "native"
    for candidate, log in [(output, b""), (observed, expected)]:
        assert not success(*flags, candidate, "-o", binary)
        assert success(binary) == log, (name, log)
    print(name, hashlib.sha256(source.read_bytes()).hexdigest(),
          f"tag={tag} payload={payload} continuation={int(tag == 1)}")


def reject(root, name, text, diagnostic):
    source = root / f"{name}.nl"
    source.write_text(text)
    output = root / "rejected.c"
    restored = success(rollback, "reject", source).decode().strip()
    for options in (["--check"], []):
        result = run(compiler, *options, source)
        assert result.returncode == 3 and not result.stdout and diagnostic in result.stderr
    for prior in (None, sentinel):
        output.unlink(missing_ok=True)
        if prior:
            output.write_bytes(prior)
        result = run(compiler, "--emit-c17-to", output, source)
        assert result.returncode == 3 and not result.stdout and diagnostic in result.stderr
        assert (output.read_bytes() if output.exists() else None) == prior
    print(name, diagnostic.decode(), "stdout=0 named unchanged", restored)


with tempfile.TemporaryDirectory(prefix="p2204-") as directory:
    root = Path(directory)
    for name, text, tag, payload in (
        ("u8-ok", u8, 1, 37),
        ("u8-err", u8.replace("usize(1) <", "usize(4) <"), 2, 91),
        ("usize-err", wide, 2, 91),
        ("usize-ok", wide.replace("usize(4) <", "usize(1) <"), 1, 301),
    ):
        positive(root, name, text, tag, payload)
    equal = u8.replace("u8(37)", "u8(53)").replace("u8(91)", "u8(53)")
    positive(root, "same-u8-ok", equal, 1, 53)
    positive(root, "same-u8-err", equal.replace("usize(1) <", "usize(4) <"), 2, 53)
    names = {"select_value": "inspect", "deliver": "decode", "acknowledge": "keep",
             "actual": "decoded", "failure": "fault", "received": "outcome"}
    renamed = re.sub(r"\b\w+\b", lambda token: names.get(token[0], token[0]), wide)
    renamed = renamed.replace("let completed =", "let unrelated = u8(59);\n    let completed =")
    positive(root, "renamed-with-copy", renamed.replace("usize(4) <", "usize(1) <"), 1, 301)
    positive(root, "direct-result-err", rewrapped, 2, 47)
    positive(root, "direct-result-ok", rewrapped.replace("usize(4) <", "usize(1) <"), 1, 613)
    positive(root, "known-ok", known, 1, 613)
    positive(root, "known-err", known.replace("::Ok(good)", "::Err(bad)"), 2, 47)
    producer, _ = known.split("\n\n", 1)
    known_result = producer + "\n\n" + rewrapped.split("\n\n", 1)[1]
    positive(root, "known-result-ok", known_result.replace("usize(4) <", "usize(1) <"), 1, 613)
    known_same = (
        known.replace("Result<usize, u8>", "Result<u8, u8>")
        .replace("good: usize", "good: u8").replace("first: usize", "first: u8")
        .replace("payload: usize) -> usize", "payload: u8) -> u8")
        .replace("usize(613)", "u8(53)").replace("u8(47)", "u8(53)")
    )
    positive(root, "known-same-ok", known_same, 1, 53)
    positive(root, "known-same-err", known_same.replace("::Ok(good)", "::Err(bad)"), 2, 53)
    err = "        Err(failure) => { return Result<u8, u8>::Err(failure); },\n"
    assert u8.count(err) == 1
    for name, text, diagnostic in (
        ("missing-arm", u8.replace(err, ""), b"P6-EXHAUSTIVENESS"),
        ("duplicate-arm", u8.replace(err, err + err), b"P6-EXHAUSTIVENESS"),
        ("wrong-payload", wide.replace("::Ok(good)", "::Ok(bad)"), b"P6-PAYLOAD-TYPE"),
        ("wrong-return", u8.replace("return Result<u8, u8>::Err(failure);",
                                    "return failure;"), b"P9-RETURN-TYPE"),
        ("wrong-instantiation", u8.replace("return Result<u8, u8>::Err(failure);",
                                           "return Result<usize, u8>::Err(failure);"),
         b"P9-RETURN-TYPE"),
        ("different-normal-result", rewrapped.replace(
            "return Result<usize, u8>::Err(saved);", "Result<u8, usize>::Ok(saved)"
        ), b"RESULT-MATCH-CONTINUATION"),
    ):
        reject(root, name, text, diagnostic)
