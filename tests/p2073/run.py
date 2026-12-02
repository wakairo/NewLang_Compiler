"""Run the actual flat usize comparison, its Bool Copy and selected u8 arm."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1984" / "run.py"))
emit, invoke, native = (support[name] for name in ("emit", "invoke", "native"))


def observe(code):
    """Read emitted locals without replacing the comparison or the branch."""
    locals_ = list(re.finditer(rb"^    const (?:_Bool|uint8_t) (nl_local_\d+) = [^;]+;", code, re.M))
    assert locals_, code
    at = locals_[-1].end()
    format_ = b",".join(b"%u" for _ in locals_)
    arguments = b", ".join(b"(unsigned)" + item[1] for item in locals_)
    output = b'\n    printf("' + format_ + b'\\n", ' + arguments + b");"
    return b"#include <stdio.h>\n" + code[:at] + output + code[at:]


def function(items):
    return "fn main() -> unit {\n" + items + "    unit\n}\n"


def selection(condition):
    return (f"    let selected = if ({condition}) {{ u8(183) }} else {{ u8(57) }};\n"
            "    let delivered = selected;\n")


def source(operands, expression):
    return function(operands + f"    let compared = {expression};\n"
                    "    let copied = compared;\n" + selection("copied"))


def check_positive(folder, compiler, host, sanitizer, text, values):
    folder.mkdir()
    code = emit(compiler, folder, text, True)
    native(folder, host, sanitizer, code, b"")
    expected = (",".join(map(str, values)) + "\n").encode()
    native(folder, host, sanitizer, observe(code), expected)


def check_refusal(folder, compiler, text, diagnostic):
    folder.mkdir()
    source_path = folder / "input.nl"
    source_path.write_text(text)
    existing, absent = folder / "existing.c", folder / "absent.c"
    original = b"/* complete prior artifact */\n"
    existing.write_bytes(original)
    before = existing.stat()
    for args in (("--check",), (), ("--emit-c17-to", existing), ("--emit-c17-to", absent)):
        run = invoke(compiler, *args, source_path)
        assert run.returncode == 3 and not run.stdout, run
        if diagnostic:
            assert diagnostic.encode() in run.stderr, run
    after = existing.stat()
    assert (after.st_ino, after.st_mtime_ns, after.st_ctime_ns) == (
        before.st_ino, before.st_mtime_ns, before.st_ctime_ns
    )
    assert existing.read_bytes() == original and set(folder.iterdir()) == {source_path, existing}


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        for tag, operation, truth in (
            ("eq", "==", (0, 1, 0)), ("ne", "!=", (1, 0, 1)),
            ("lt", "<", (1, 0, 0)), ("le", "<=", (1, 1, 0)),
            ("gt", ">", (0, 0, 1)), ("ge", ">=", (0, 1, 1)),
        ):
            for index, ((lhs, rhs), value) in enumerate(zip(((0, 47), (47, 47), (47, 0)), truth)):
                operands = f"    let left = usize({lhs});\n    let right = usize({rhs});\n"
                chosen = 183 if value else 57
                check_positive(root / f"{tag}-{index}", compiler, host, sanitizer,
                               source(operands, f"left {operation} right"),
                               (value, value, chosen, chosen))

        for tag, operation in (("le", "<="), ("ge", ">=")):
            check_positive(root / f"literal-{tag}", compiler, host, sanitizer,
                           source("", f"usize(0) {operation} usize(0)"), (1, 1, 183, 183))
            check_positive(root / f"direct-{tag}", compiler, host, sanitizer,
                           function(selection(f"usize(0) {operation} usize(0)")), (183, 183))

        # This exact source was a refusal in p1875 before usize dispatch.
        prior = ("fn main() -> unit { let x = usize(7); let y = usize(9); "
                 "let bad = x != y; unit }\n")
        check_positive(root / "former-quantity-refusal", compiler, host, sanitizer, prior, (1,))

        for name, expression, diagnostic in (
            ("mixed-ne", "usize(47) != u8(47)", "[ADDR-COMPARISON-TYPE]"),
            ("mixed-le", "usize(47) <= u8(47)", "[USIZE-COMPARISON-TYPE]"),
            ("mixed-gt", "usize(47) > u8(47)", "[USIZE-COMPARISON-TYPE]"),
            ("mixed-ge", "usize(47) >= u8(47)", "[USIZE-COMPARISON-TYPE]"),
            ("split-ne", "usize(0) ! = usize(47)", None),
            ("split-le", "usize(0) < = usize(47)", None),
            ("split-ge", "usize(0) > = usize(47)", None),
            ("chain", "usize(0) <= usize(47) > usize(0)", "[USIZE-COMPARISON-SOURCE-PRECISION]"),
            ("shift", "usize(0) >> usize(47)", None),
            ("unresolved", "usize(0) >= missing", None),
        ):
            check_refusal(root / name, compiler, function(f"    let bad = {expression};\n"), diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
