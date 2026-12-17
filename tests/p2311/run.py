"""Replay the nine frozen #2303 and #2308 oracles through ordinary entry points."""

import hashlib
import os
from pathlib import Path
import resource
import runpy
import signal
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
CONTRACTS = runpy.run_path(str(HERE.parent / "p2304" / "run.py"))
success, run, native, assert_preserved = (
    CONTRACTS[name] for name in ("success", "run", "native", "assert_preserved")
)
DEFAULT = ()
ASSUME = ("--contracts=assume",)
EXPLICIT_CHECK = ("--contracts=check",)

# Published FIRST receipts in NewLang_Compiler #2303 and NewLang_Evidence
# bdc963a66b35352ebd8ef3677f69a3fa14063104, r2308-20261217.
FROZEN = {
    "r2303/01-div-order-copy.nl": "1aa5e95c4868d5bf6b182961386014dd97ac24d407767918dfa3d6c2c167c136",
    "r2303/02-add-sub-bounds.nl": "bc5bd788e739bf34b0008aa39f0bc895e19b7947606b4c55945c4adeadce6d58",
    "r2303/03-div-other-value.nl": "7e2e6c8144f094df92c9b34f06da4b2fe4d0b853986762c44a3d4d08b6158896",
    "r2303/04-false-check-trap.nl": "3ad4ebe403ecf3a5ab4ef1f7f605f3e665ac4519e4e43e9fac9a61581c913961",
    "r2308/r01_read_forward.nl": "1b8917242927ac1cce6280e526395e781af9c17f54e82a927ade843ed8c0d486",
    "r2308/r02_store_then_read.nl": "0a2d547c7085bf099e11748794e5fb8ca0b6e625006d79c7e3ffec4fafe159b8",
    "r2308/r03_replace_old_new.nl": "769d0d29e7915e2b2828b2236261a5c43fda6b322b923caa9b44c0ede3fee806",
    "r2308/r04_read_mode_reject.nl": "ac07053524bde390bcadb7f465370af02245a91302dd8afaf22029216f556573",
    "r2308/r05_ref_escape_reject.nl": "e18ff34b28f86307ecfd2b1efe2bbf549becbf804bfe5b80740cea56889f9bc8",
}


def emitted(raw, compiler, source, flags):
    assert not success(raw, "check", compiler, *flags, "--check", source)
    code = success(raw, "emit", compiler, *flags, source)
    target = raw / "named.c"
    assert not success(raw, "named", compiler, *flags, "--emit-c17-to", target, source)
    assert code and target.read_bytes() == code
    return code


def observe(raw, observer, source, evidence, *, names_only=False):
    flags = ("--names-only",) if names_only else ()
    owned = success(raw, "owned", observer, *flags, source)
    for line in evidence:
        assert line.encode() in owned.splitlines(), (line, owned)


def refuse(raw, compiler, source, flags, diagnostic):
    checked = run(raw, "check", compiler, *flags, "--check", source)
    assert checked.returncode == 3 and not checked.stdout, checked
    assert diagnostic in checked.stderr, checked
    assert_preserved(raw, compiler, source, flags, 3, diagnostic)


def execution_options(sanitizer):
    if sanitizer == "none":
        return ()
    return (f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
            "-fno-omit-frame-pointer", "-fno-pie", "-no-pie")


def terminal_observation(raw, host, sanitizer, source, trap):
    for opt in ("-O0", "-O2"):
        exe = raw / ("terminal" + opt)
        assert not success(raw, "host" + opt, host, "-std=c17", "-pedantic-errors",
                           "-Wall", "-Wextra", "-Werror", *execution_options(sanitizer),
                           opt, source, "-o", exe)
        if trap:
            result = run(raw, "trap" + opt, exe)
            assert (result.returncode == -signal.SIGABRT and not result.stdout and
                    b"NewLang: assertion failed" in result.stderr), result
        else:
            try:
                result = subprocess.run([str(exe)], capture_output=True, timeout=1)
            except subprocess.TimeoutExpired as timeout:
                assert not timeout.stdout and not timeout.stderr, timeout
            else:
                raise AssertionError(("nonterminating observation returned", result))
        exe.unlink()


def main(compiler, observer, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    compiler, observer = (os.path.join(".", os.path.relpath(p))
                          for p in (compiler, observer))
    sources = {name: Path(os.path.relpath(HERE / name)) for name in FROZEN}
    for name, path in sources.items():
        assert hashlib.sha256(path.read_bytes()).hexdigest() == FROZEN[name], name
    with TemporaryDirectory(prefix="p2311-") as directory:
        root = Path(os.path.relpath(directory))
        for name, expected in (
            ("r01_read_forward", ("root-read x 7",)),
            ("r02_store_then_read", ("root-read x 9",)),
            ("r03_replace_old_new", ("root-write x 4 9", "root-read x 9")),
        ):
            source = sources[f"r2308/{name}.nl"]
            raw = root / name
            raw.mkdir()
            observe(raw, observer, source, expected)
            code = emitted(raw, compiler, source, DEFAULT)
            native(raw, source, host, sanitizer, "original", code, b"")
            if name == "r02_store_then_read":
                assert b"nl_replace_old_" not in code
            print(name, "original owned and native oracle PASS", flush=True)

        for name in ("01-div-order-copy", "02-add-sub-bounds"):
            source = sources[f"r2303/{name}.nl"]
            for mode, flags in (("default", DEFAULT), ("assume", ASSUME)):
                raw = root / (name + "-" + mode)
                raw.mkdir()
                observe(raw, observer, source, ("no-normal-loop 0 1",),
                        names_only=True)
                code = emitted(raw, compiler, source, flags)
                assert b"for (;;) {" in code and b"continue;" in code
                assert b"nl_loop_value_" not in code
                if mode == "default":
                    assert success(raw, "explicit-check", compiler, *EXPLICIT_CHECK,
                                   source) == code
                native(raw, source, host, sanitizer, "original", code, b"")
            print(name, "original owned and native oracle PASS", flush=True)

        for name, diagnostic in (
            ("r2308/r04_read_mode_reject.nl", b"P3-TYPE-MISMATCH"),
            ("r2308/r05_ref_escape_reject.nl", b"P8-EXIT-DEPENDENCY"),
            ("r2303/03-div-other-value.nl", b"USIZE-DIVISION-ZERO"),
        ):
            for mode, flags in (("default", DEFAULT), ("assume", ASSUME)):
                raw = root / (sources[name].stem + "-" + mode)
                raw.mkdir()
                refuse(raw, compiler, sources[name], flags, diagnostic)
            print(name, "oracle rejection and output preservation PASS", flush=True)

        raw = root / "false-check"
        raw.mkdir()
        emitted(raw, compiler, sources["r2303/04-false-check-trap.nl"], DEFAULT)
        terminal_observation(raw, host, sanitizer, raw / "named.c", trap=True)

        raw = root / "wrong-observation"
        raw.mkdir()
        source = raw / "source.nl"
        source.write_bytes(sources["r2303/01-div-order-copy.nl"].read_bytes().replace(
            b"observe(quotient, usize(7));", b"observe(quotient, usize(8));"))
        emitted(raw, compiler, source, DEFAULT)
        terminal_observation(raw, host, sanitizer, raw / "named.c", trap=False)

        for operation, source_name in (
            ("read", "r2308/r01_read_forward.nl"),
            ("store", "r2308/r02_store_then_read.nl"),
        ):
            raw = root / ("shadowed-" + operation)
            raw.mkdir()
            source = raw / "source.nl"
            source.write_text(sources[source_name].read_text().replace(
                "fn main() -> unit {\n",
                f"fn main() -> unit {{\n    let {operation} = usize(1);\n"))
            refuse(raw, compiler, source, DEFAULT, b"P3-NOT-CALLABLE")

        for replacement, diagnostic in (("continue(usize(0));", b"P14-CONTINUE-ARITY"),
                                         ("unit", b"P14-BODY-FALLTHROUGH")):
            raw = root / diagnostic.decode()
            raw.mkdir()
            source = raw / "source.nl"
            source.write_text(sources["r2303/01-div-order-copy.nl"].read_text().replace(
                "continue();", replacement))
            refuse(raw, compiler, source, DEFAULT, diagnostic)

        for integer in ("u8", "usize"):
            raw = root / ("read-then-write-" + integer)
            raw.mkdir()
            source = raw / "source.nl"
            source.write_text(f"""fn main() -> unit {{
    let x = {integer}(4);
    let before = loan_read(x) {{ |r| let alias = r; read(alias) }};
    let old = loan_write(x) {{ |w| replace(w, {integer}(9)) }};
    let after = loan_read(x) {{ |r| read(r) }};
    assert(before == {integer}(4));
    assert(old == {integer}(4));
    assert(after == {integer}(9));
    unit
}}
""")
            observe(raw, observer, source, ("root-read x 4", "root-write x 4 9",
                                            "root-read x 9"))
            code = emitted(raw, compiler, source, DEFAULT)
            native(raw, source, host, sanitizer, "sibling", code, b"")

        raw = root / "carried-divergence"
        raw.mkdir()
        source = raw / "source.nl"
        source.write_text("""fn select(actual: u8, expected: u8) -> u8 {
    if (actual == expected) {
        expected
    } else {
        loop (carried = u8(1)) { continue(carried); }
    }
}
fn main() -> unit {
    let selected = select(u8(9), u8(9));
    assert(selected == u8(9));
    unit
}
""")
        observe(raw, observer, source, ("no-normal-loop 1 1",), names_only=True)
        code = emitted(raw, compiler, source, DEFAULT)
        assert b"nl_loop_value_" not in code
        native(raw, source, host, sanitizer, "sibling", code, b"")
        print("trap, bounded noncompletion, and integer siblings PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
