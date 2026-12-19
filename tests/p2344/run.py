"""Core Bool word contexts and the Deferred Array member diagnostic."""

from pathlib import Path
import resource
import runpy
import signal
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331/run.py"))
ARRAY_FIELD = b"fixed Array as a struct field is Deferred under section 25.2b"
RESERVED_NAMES = {
    "local": "fn main() -> unit { let true = u8(1); unit }",
    "function": "fn false() -> unit { unit } fn main() -> unit { unit }",
    "formal": "fn choose(true: u8) -> u8 { u8(1) } fn main() -> unit { unit }",
    "loop-parameter": "fn main() -> unit { loop (false=usize(0)) { break unit; }; unit }",
    "loan-binder": "fn main() -> unit { let x=u8(3); loan_read(x) {|true| unit }; unit }",
    "product-name": "struct true { active: u8 } fn main() -> unit { unit }",
    "type-formal": "struct Packet<false> { marker: u8, entry: false } fn main() -> unit { unit }",
    "payload-binder": "sum Flag { present(u8) } fn main() -> unit { "
                      "let f=Flag::present(u8(2)); match f { present(true) => { unit } }; unit }",
}


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2344-") as tmp:
        root = Path(tmp)

        def case(name):
            outputs = root / name
            outputs.mkdir()
            return outputs

        def source(name, text):
            path = root / (name + ".nl")
            path.write_text(text + "\n")
            return path

        SUPPORT["native"](compiler, host, sanitizer, HERE / "bool.nl", case("bool"))
        local = source("array-value", "fn pass(x: Array<u8,2>) -> Array<u8,2> { x }\n"
                       "fn main() -> unit { let a=pass(Array<u8,2>{u8(27),u8(41)}); a; unit }")
        SUPPORT["native"](compiler, host, sanitizer, local, case("array-value"))
        for name, text in RESERVED_NAMES.items():
            SUPPORT["reject"](compiler, source(name, text), case(name), "P10-RESERVED-NAME")
        for word in ("true", "false"):
            name = word + "-call"
            SUPPORT["reject"](compiler, source(name, f"fn main() -> unit {{ {word}(); unit }}"),
                              case(name), "P3-UNKNOWN-CALLEE")
        for name, text, diagnostic in (
            ("cast-from-bool", "let x = u8(true);", "NUMERIC-CONVERSION-TYPE"),
            ("cast-to-bool", "let x = bool(u8(1));", "P3-UNKNOWN-CALLEE"),
            ("numeric-condition", "if (u8(1)) { unit } else { unit };", "P13-IF-CONDITION"),
            ("bool-pattern", "match false { false => { unit }, true => { unit } };",
             "P9-MATCH-PRECISION"),
        ):
            SUPPORT["reject"](compiler, source(name, f"fn main() -> unit {{ {text} unit }}"),
                              case(name), diagnostic)
        for name, text in (
            ("array-2", "Array<u8,2>"), ("array-4", "Array<u8,4>"),
            ("array-nested", "Array<Array<u8,2>,2>"),
        ):
            path = source(name, f"struct Packet {{ values: {text} }}\nfn main() -> unit {{ unit }}")
            SUPPORT["reject"](compiler, path, case(name), "PRODUCT-MEMBER-TYPE", ARRAY_FIELD)

        # In checked mode the exact false literal reaches the ordinary trap.
        path = source("false-assertion", "fn main() -> unit { assert(false); unit }")
        assert not SUPPORT["success"](compiler, "--check", path)
        code = root / "trap.c"
        code.write_bytes(SUPPORT["success"](compiler, path))
        executable = root / "trap"
        for opt in ("-O0", "-O2"):
            SUPPORT["success"](host, *SUPPORT["STRICT"], opt, code, "-o", executable)
            run = SUPPORT["run"](executable)
            assert run.returncode == -signal.SIGABRT and not run.stdout, run
            assert run.stderr == b"NewLang: assertion failed\n", run


if __name__ == "__main__":
    main(*sys.argv[1:])
