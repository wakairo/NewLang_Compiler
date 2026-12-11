"""Exercise the actual Bool argument and return carriers in ordinary C17 calls."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "p2143"))
from scalar_native import positive as trace_native
support = runpy.run_path(str(here.parent / "p1984" / "run.py"))
emit, invoke, native = (support[name] for name in ("emit", "invoke", "native"))


def observe(code):
    """Observe the emitted scalar values without replacing any calculation."""
    functions = re.compile(
        rb"^static (void|_Bool) nl_fn_\d+\(([^\n]+)\)\n\{\n(.*?)^}\n",
        re.M | re.S,
    )
    edits = []
    for fn in functions.finditer(code):
        if fn[1] == b"_Bool":
            parameter = re.fullmatch(rb"(?:const )?_Bool (nl_local_\d+)", fn[2])
            returned = re.search(rb"^    return (nl_(?:local|call|binary)_\d+);$", fn[3], re.M)
            assert parameter and returned, fn[0]
            edits.append((fn.start(3), b'    printf("actual %u\\n", (unsigned)' + parameter[1] + b');\n'))
            edits.append((fn.start(3) + returned.start(),
                          b'    printf("return %u\\n", (unsigned)' + returned[1] + b');\n'))
        else:
            names = re.findall(rb"^    const _Bool (nl_(?:local|call)_\d+) = ", fn[3], re.M)
            assert len(names) == 9, fn[0]
            operands = b", ".join(b"(unsigned)" + name for name in names)
            end = fn[3].rfind(b"    return;\n")
            position = fn.start(3) + end if end >= 0 else fn.end(3)
            edits.append((position,
                          b'    printf("caller %u %u %u %u %u %u %u %u %u\\n", ' + operands + b');\n'))
    assert edits
    for position, observation in reversed(edits):
        code = code[:position] + observation + code[position:]
    return b"#include <stdio.h>\n" + code


def relay(source, body):
    source = source.replace("retain_signal(within)", "relay_signal(within)")
    source = source.replace("retain_signal(outside)", "relay_signal(outside)")
    return source.replace("fn main()", f"fn relay_signal(input: bool) -> bool {{\n{body}\n}}\n\nfn main()")


def reject_check(compiler, folder, source, diagnostic):
    path, existing, absent = (folder / name for name in ("input.nl", "existing.c", "absent.c"))
    path.write_text(source)
    sentinel = b"/* complete prior artifact */\n"
    existing.write_bytes(sentinel)
    before = existing.stat()
    for args in (("--check",), (), ("--emit-c17-to", existing), ("--emit-c17-to", absent)):
        run = invoke(compiler, *args, path)
        assert run.returncode == 3 and not run.stdout and diagnostic in run.stderr, run
    after = existing.stat()
    assert (after.st_ino, after.st_mtime_ns, after.st_ctime_ns) == (
        before.st_ino, before.st_mtime_ns, before.st_ctime_ns
    )
    assert existing.read_bytes() == sentinel and set(folder.iterdir()) == {path, existing}


def main(compiler, host, sanitizer):
    direct = (here / "direct.nl").read_text()
    explicit = direct.replace("    retained\n", "    return retained;\n")
    commented = explicit.replace("return retained;",
                                 "return // the checked Copy follows\n    retained;")
    unreachable_binding = explicit.replace(
        "    return retained;\n", "    return retained;\n    let unused = input;\n")
    unreachable_tail = explicit.replace(
        "    return retained;\n", "    return retained;\n    input\n")
    commented_binding = commented.replace(
        "    retained;\n", "    retained;\n    let unused = input;\n")
    commented_tail = commented.replace(
        "    retained;\n", "    retained;\n    input\n")
    bound = relay(direct, "    let forwarded = retain_signal(input);\n"
                         "    let retained = forwarded;\n    return retained;")
    tail = relay(direct, "    retain_signal(input)")
    equality = tail.replace("usize(4) < usize(13)", "usize(4) == usize(4)")
    equality = equality.replace("usize(19) < usize(6)", "usize(19) == usize(6)")
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name, text, depth in (("direct", direct, 1), ("explicit", explicit, 1),
                                  ("explicit-commented", commented, 1),
                                  ("unreachable-binding", unreachable_binding, 1),
                                  ("unreachable-tail", unreachable_tail, 1),
                                  ("commented-binding", commented_binding, 1),
                                  ("commented-tail", commented_tail, 1),
                                  ("bound", bound, 2), ("tail", tail, 2),
                                  ("equality", equality, 2)):
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, text, True)
            if name in ("explicit-commented", "unreachable-binding",
                        "unreachable-tail", "commented-binding", "commented-tail"):
                assert code == (root / "explicit" / "existing.c").read_bytes()
            native(folder, host, sanitizer, code, b"")
            expected = (b"actual 1\n" * depth + b"return 1\n" * depth +
                        b"actual 0\n" * depth + b"return 0\n" * depth +
                        b"caller 1 0 1 1 0 0 1 0 1\n")
            native(folder, host, sanitizer, observe(code), expected)

        callers = (
            direct.replace("    retained\n", "    usize(17) < usize(3)\n"),
            direct.replace("retain_signal(outside)", "retain_signal(accepted)"),
            tail.replace("    retain_signal(input)\n", "    leaf_relay(input)\n") +
            "\nfn leaf_relay(input: bool) -> bool { retain_signal(input) }\n",
        )
        for index, text in enumerate(callers):
            folder = root / f"outside-profile-{index}"
            folder.mkdir()
            if index:
                emit(compiler, folder, text, False)
                continue
            code = emit(compiler, folder, text, True)
            native(folder, host, sanitizer, code, b"")
            native(folder, host, sanitizer, observe(code),
                   b"actual 1\nreturn 0\nactual 0\nreturn 0\n"
                   b"caller 1 0 0 0 0 0 0 0 1\n")

        flags = [] if sanitizer == "none" else [
            "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
        ]
        for condition, selected in (("accepted_copy", 173), ("rejected_copy", 57)):
            file = root / ("choose-" + condition + ".nl")
            file.write_text(direct.replace(
                "    let original = within;",
                f"    let choice = if ({condition}) {{ u8(173) }} else {{ u8(57) }};"))
            trace_native(compiler, host, flags, root, file, ("main", "retain_signal"),
                         ["call main", "local 1", "local 0", "call retain_signal 1",
                          "return retain_signal 1", "local 1", "call retain_signal 0",
                          "return retain_signal 0", "local 0", "local 1", "local 0",
                          f"local {selected}"])

        for name, text, diagnostic in (
            ("wrong-type", direct.replace("retain_signal(within)", "retain_signal(u8(7))"),
             b"[P3-TYPE-MISMATCH]"),
            ("shadowed", direct.replace("    let accepted =",
                                        "    let retain_signal = within;\n    let accepted ="),
             b"[P3-NOT-CALLABLE]"),
        ):
            folder = root / name
            folder.mkdir()
            reject_check(compiler, folder, text, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
