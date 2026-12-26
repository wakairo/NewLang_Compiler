"""Run the frozen and adjacent ordinary closed-sum source cases."""
from hashlib import sha256
import json
from pathlib import Path
import re
import resource
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
FIRST = HERE / "first"
SOURCE = HERE / "source"
SENTINEL = b"/* preceding checked artifact */\n"
NORMAL_FLAGS = ("-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror")


def run(*args):
    return subprocess.run(args, capture_output=True, timeout=45)


def success(*args):
    result = run(*args)
    assert result.returncode == 0 and not result.stderr, (args, result)
    return result.stdout


def refuse(compiler, path, directory, code, status=3, library=False):
    named = directory / "existing.c"
    named.write_bytes(SENTINEL)
    before = named.stat()
    for options in (("--check",), (), ("--emit-c17-to", named),
                    ("--emit-c17-to", directory / "absent.c")):
        p = run(compiler, *options, path)
        if library and options == ("--check",):
            assert p.returncode == 0 and not p.stdout and not p.stderr, p
        else:
            assert p.returncode == status and not p.stdout, p
            assert f"[{code}]".encode() in p.stderr, p
    after = named.stat()
    assert (before.st_ino, before.st_mtime_ns) == (after.st_ino, after.st_mtime_ns)
    assert named.read_bytes() == SENTINEL and set(directory.iterdir()) == {named}
    print(path.stem, code, "output preserved", flush=True)


def instrument(code, functions):
    for ident, label, form in functions:
        # Only instrument the one emitted definition. IDs are from the
        # genuine source-issued world, never guessed from listing order.
        regex = re.compile(rf"^static [^\n]+ nl_fn_{ident}\(const [^,\n]+ (nl_local_\d+)[^\n]*\n\{{\n", re.M)

        def trace(match):
            parameter = match[1]
            if form == "tag":
                payload = f"(uintmax_t){parameter}.tag"
            elif form == "pair":
                other = re.search(r"nl_local_\d+\)\n", match[0])[0][:-2]
                return match[0] + (
                    f'    printf("{label} %ju %ju\\n", (uintmax_t){parameter}.tag, '
                    f'(uintmax_t){other}.tag);\n')
            else:
                payload = f"(uintmax_t){parameter}"
            return match[0] + f'    printf("{label} %ju\\n", {payload});\n'

        code, edits = regex.subn(trace, code)
        assert edits == 1, (ident, label)
    return ("#include <stdio.h>\n" + code).encode()


def native(host, sanitizer, directory, name, code, expected):
    c_source = directory / f"{name}.c"
    c_source.write_bytes(code)
    flags = list(NORMAL_FLAGS)
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"))
    for opt in ("-O0", "-O2"):
        binary = directory / "native"
        success(host, *flags, opt, c_source, "-o", binary)
        assert success(binary).decode().splitlines() == expected, (name, opt)
    print(name, "strict native O0/O2", expected, flush=True)


def positive(compiler, probe, host, sanitizer, directory, path, observer=None):
    assert not success(compiler, "--check", path)
    named = directory / "named.c"
    named.write_bytes(SENTINEL)
    emitted = success(compiler, path)
    assert emitted and not success(compiler, "--emit-c17-to", named, path)
    assert emitted == named.read_bytes()
    native(host, sanitizer, directory, "plain", emitted, [])
    if observer:
        mode, symbols, forms, expected = observer
        ids = [int(i) for i in success(probe, mode, path, *symbols).split()]
        traces = zip(ids, symbols, forms, strict=True)
        native(host, sanitizer, directory, "observed",
               instrument(emitted.decode(), traces), expected)
    if path.stem == "transport":
        # Negative: the backend asserts the completed compiler-side layout.
        wrong, edits = re.subn(
            rb'(sizeof\(nl_type_\d+\) == )(\d+)([^\n]*"NewLang closed sum target layout")',
            lambda m: m[1] + str(int(m[2]) + 1).encode() + m[3],
            emitted, count=1)
        assert edits == 1
        incompatible = directory / "incompatible.c"
        incompatible.write_bytes(wrong)
        result = run(host, *NORMAL_FLAGS, "-fsyntax-only", incompatible)
        assert result.returncode != 0 and b"NewLang closed sum target layout" in result.stderr


def main(compiler, probe, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    for line in (FIRST / "inputs.sha256").read_text().splitlines():
        digest, name = line.split()
        assert sha256((FIRST / name).read_bytes()).hexdigest() == digest, name
    assert len(json.loads((FIRST / "oracle.json").read_text())) == 22
    negative = {
        "absent-payload": "P6-CONSTRUCTOR-SHAPE",
        "cycle": "SUM-CONTAINMENT-CYCLE",
        "duplicate-arm": "P6-EXHAUSTIVENESS",
        "duplicate-name": "AVS-DECL-REGISTRATION",
        "duplicate-variant": "SUM-DUPLICATE-VARIANT",
        "empty": "SUM-DECL-EMPTY",
        "extra-payload": "P6-CONSTRUCTOR-SHAPE",
        "function-collision": "SUM-DECL-REGISTRATION",
        "missing-arm": "P6-EXHAUSTIVENESS",
        "underscore": "SUM-VARIANT-LABEL",
        "unknown-type": "P3-UNKNOWN-TYPE",
        "wrapped-cycle": "SUM-CONTAINMENT-CYCLE",
        "wrong-actual": "P11-DUPLICATE-FUNCTION",  # Frozen uses the prelude name.
        "wrong-arm": "P6-UNKNOWN-VARIANT",
        "wrong-constructor": "P6-UNKNOWN-VARIANT",
        "wrong-payload": "P6-PAYLOAD-TYPE",
    }
    siblings = {
        "option-result-unknown": "P3-UNKNOWN-TYPE",
        "wrong-actual-distinct-name": "P3-TYPE-MISMATCH",
    }
    observers = {
        "transport": ("transport", ["sum", "forward", "observe", "detail", "option", "mark"],
                      ["scalar", "tag", "tag", "tag", "tag", "tag"],
                      ["sum 71", "forward 2", "sum 71", "forward 3", "observe 2",
                       "sum 71", "observe 2", "sum 71", "observe 3", "observe 1",
                       "observe 4", "detail 1", "sum 89", "observe 5", "option 2",
                       "observe 5", "option 1", "mark 2", "mark 1"]),
        "ordered-actuals": ("observe", ["incoming", "take_pair"], ["scalar", "pair"],
                            ["incoming 11", "incoming 22", "take_pair 2 3"]),
        "wide-scalars-named-byte": ("observe", ["octet"], ["scalar"], ["octet 67"]),
    }
    with TemporaryDirectory(prefix="p2324-") as tmp:
        directory = Path(tmp)

        def case(name):
            root = directory / name
            root.mkdir()
            return root

        positive(compiler, probe, host, sanitizer, case("transport"),
                 FIRST / "transport.nl", observers["transport"])
        positive(compiler, probe, host, sanitizer, case("one-empty"),
                 FIRST / "one-empty.nl")
        for name in ("one-empty-comparison", "unit-loose", "nested-match",
                     "case-sensitive", "ordinary-u32-option", "ordered-actuals",
                     "wide-scalars-named-byte", "mixed-return",
                     "sixteen-return", "option-all-return", "rollback",
                     "borrowed", "authority-payload"):
            positive(compiler, probe, host, sanitizer, case(name),
                     SOURCE / f"{name}.nl", observers.get(name))
        positive(compiler, probe, host, sanitizer, case("spec-reading-entry"),
                 FIRST / "spec-reading-entry.nl")
        for name, code in negative.items():
            refuse(compiler, FIRST / f"{name}.nl", case(name), code)
        for name, code in siblings.items():
            refuse(compiler, SOURCE / f"{name}.nl", case(name), code)
        for path in (FIRST / "no-entry.nl", FIRST / "spec-reading.nl",
                     SOURCE / "invalid-entry.nl", SOURCE / "forward-layout.nl"):
            refuse(compiler, path, case(path.stem), "C17-ENTRY-SIGNATURE", 4, True)
        # A unit without an entry is checked, but it is no program.
        refuse(compiler, FIRST / "entry-control.nl", case("entry-control"), "P3-UNKNOWN-CALLEE", 3, True)
        success(probe, "layout", SOURCE / "forward-layout.nl")


if __name__ == "__main__":
    main(*sys.argv[1:])
