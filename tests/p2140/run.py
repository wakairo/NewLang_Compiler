"""Check the actual selected arm, call order, Return and caller Copies."""
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
support = runpy.run_path(str(HERE.parent / "p2137" / "run.py"))
run, target_probe = support["run"], support["target_probe"]
FUNCTION = re.compile(
    rb"^static (void|_Bool|uint8_t|size_t) (nl_fn_(\d+))\(([^)]*)\)\n\{\n(.*?)^}\n",
    re.M | re.S,
)
LOCAL = re.compile(rb"^    const (?:_Bool|uint8_t|size_t) (nl_local_\d+) = [^;]+;$",
                   re.M)
RETURN = re.compile(rb"^    return ([^;]+);$", re.M)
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
                return (b"    const " + c_type + b" observed_result = " + line[1] +
                        b";\n" + print_values(b"return " + name, [b"observed_result"]) +
                        b"    return observed_result;")
            body, count = RETURN.subn(returned, body)
            assert count == 1, body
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


def main(compiler, host, sanitizer):
    flags = [] if sanitizer == "none" else [
        "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
    ]
    choose = ["call main", "call choose 704 9001 57", "call keep 9001 57",
              "return keep 9001", "return choose 9001", "local 9001",
              "call choose 639 9001 57", "call keep 57 9001", "return keep 57",
              "return choose 57", "local 57", "call keep 9001 57",
              "return keep 9001", "local 9001", "local 57"]
    inline = ["call main"]
    for amount, answer in ((640, 511), (639, 23)):
        inline += ["call count 9", "return count 9", f"call within {amount}",
                   f"return within {int(amount >= 640)}", f"call count {answer}",
                   f"return count {answer}", "call count 7", "return count 7",
                   f"call use 9 {answer} 7", f"return use {answer}", f"local {answer}"]
    inline += ["local 511", "local 23"]
    with TemporaryDirectory(prefix="p2140-") as tmp:
        root = Path(tmp)
        names = ("main", "choose", "keep")
        text = (HERE / "composed.nl").read_text()
        positive(compiler, host, flags, root, HERE / "composed.nl", names, choose)
        explicit = root / "explicit.nl"
        explicit.write_text(text.replace("    if (enough)", "    return // value follows\n    if (enough)")
                            .replace("keep(small, large)\n    }", "keep(small, large)\n    };"))
        positive(compiler, host, flags, root, explicit, names, choose)
        nested = root / "nested-local.nl"
        nested.write_text(text.replace(
            "        let chosen = keep(large, small);\n        chosen",
            "        let large = if (small < large) { keep(large, small) } else { small };\n        large",
        ).replace("        keep(small, large)", "        let large = keep(small, large);\n        large"))
        positive(compiler, host, flags, root, nested, names, choose)

        actuals = ("main", "within", "count", "use")
        original = positive(compiler, host, flags, root, HERE / "inline.nl", actuals, inline)
        trivia = root / "trivia.nl"
        trivia.write_bytes((HERE / "inline.nl").read_text()
                           .replace("{ count(usize(511)) } else", "{ // true arm\n count(usize(511)) }\nelse")
                           .replace("\n", "\r\n").encode())
        assert positive(compiler, host, flags, root, trivia, actuals, inline) == original
        positive(compiler, host, flags, root, HERE / "legacy.nl", ("main", "within"),
                 ["call main", "local 704", "call within 704", "return within 1",
                  "local 9001", "local 9001"])
        target_probe(host, root, "other-size-t", root / "inline.c",
                     "#if SIZE_MAX == UINTMAX_C(65535)\n"
                     "#undef SIZE_MAX\n#define SIZE_MAX UINTMAX_C(255)\n"
                     "#else\n#undef SIZE_MAX\n"
                     "#define SIZE_MAX UINTMAX_C(65535)\n#endif\n",
                     b"NewLang usize target mismatch")
        negative(compiler, root, HERE / "terminating-arm.nl", 0, 4,
                 b"V1-BACKEND-UNSUPPORTED")
        for name, variant, diagnostic in (
            ("wrong-arm", text.replace("keep(small, large)", "u8(57)"),
             b"[P13-IF-RESULT]"),
            ("wrong-actual", text.replace("keep(small, large)", "keep(u8(57), large)"),
             b"[P3-TYPE-MISMATCH]"),
            ("wrong-arity", text.replace("keep(small, large)", "keep(small)"),
             b"[P3-ARITY]"),
            ("shadowed-callee", text.replace("        keep(small, large)",
                                             "        let keep = large;\n        keep(small, large)"),
             b"[P3-NOT-CALLABLE]"),
        ):
            path = root / (name + ".nl")
            path.write_text(variant)
            negative(compiler, root, path, 3, 3, diagnostic)
    print("P2140 old/new usize IF, selected call order, lexical Copy, target and refusal checks passed")


if __name__ == "__main__":
    main(*sys.argv[1:])
