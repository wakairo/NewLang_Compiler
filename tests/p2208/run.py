"""Exercise the issued writer, old-value Copy, and caller field observations."""

import hashlib
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
support = runpy.run_path(str(here.parent / "p1997" / "run.py"))
emit, invoke, check_refusal = (support[key] for key in ("emit", "invoke", "check_refusal"))


def rewrite_body(code, function, rewrite):
    marker = rb"(^static (?:void|uint8_t) nl_fn_" + str(function).encode()
    pattern = marker + rb"\([^\n]+\)\n\{\n)(.*?)(^\}\n)"
    code, count = re.subn(pattern, lambda m: m[1] + rewrite(m[2]) + m[3],
                          code, flags=re.M | re.S)
    assert count == 1, function
    return code


def instrument(code, ids):
    caller, writer, ref, root, index, old, current, sibling, copied = ids
    ref = f"nl_local_{ref}".encode()
    target = f"nl_local_{root}.f{index}"
    neighbor = f"nl_local_{root}.f{1 - index}"

    def writer_body(body):
        store = rb"^    \*" + ref + rb" = [^;\n]+;\n"
        body, count = re.subn(
            store, lambda m: b"    if (" + ref + b" != p2208_target) abort();\n"
            + m[0] + b"    ++p2208_changes;\n", body, flags=re.M,
        )
        assert count == 1
        return body

    def caller_body(body):
        anchor = f"    (void)nl_local_{root};\n".encode()
        assert body.count(anchor) == 1 and body.count(b"    return;\n") == 1
        values = ", ".join(f"(unsigned)nl_local_{i}" for i in (old, current, sibling, copied))
        check = (f'    printf("%u %u %u %u %u %u %u\\n", {values}, '
                 f'(unsigned){target}, (unsigned){neighbor}, p2208_changes);\n')
        return body.replace(anchor, anchor + f"    p2208_target = &{target};\n".encode()).replace(
            b"    return;\n", check.encode() + b"    return;\n",
        )

    code = rewrite_body(rewrite_body(code, writer, writer_body), caller, caller_body)
    return (b"#include <stdio.h>\n#include <stdlib.h>\n#include <stdint.h>\n"
            b"static uint8_t *p2208_target;\nstatic unsigned p2208_changes;\n" + code)


def verify_native(folder, host, sanitizer, opt, code, expected):
    source = folder / "reference.c"
    output = folder / "reference"
    source.write_bytes(code)
    flags = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", opt]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                  "-fno-omit-frame-pointer"]
        if sanitizer == "address":
            flags += ["-fno-pie", "-no-pie"]
    built = invoke(host, *flags, source, "-o", output)
    assert built.returncode == 0 and not (built.stdout or built.stderr), built
    executed = invoke(output)
    assert executed.returncode == 0 and not executed.stderr and executed.stdout == expected, executed


def positive(compiler, probe, host, sanitizer, opt, folder, text, index, values):
    code = emit(compiler, folder, text, True)
    observed = invoke(probe, folder / "input.nl")
    assert observed.returncode == 0 and not observed.stderr, observed
    ids = [int(field) for field in observed.stdout.split()]
    assert len(ids) == 12 and ids[4] == index and tuple(ids[9:]) == values, ids
    verify_native(folder, host, sanitizer, opt, code, b"")
    old, new, neighbor = values
    expected = f"{old} {new} {neighbor} {old} {new} {neighbor} 1\n".encode()
    verify_native(folder, host, sanitizer, opt, instrument(code, ids[:9]), expected)
    print(folder.name, hashlib.sha256(text.encode()).hexdigest(),
          f"index={index} old={old} current={new} sibling={neighbor} changes=1 scope=closed")
    return code


def main(compiler, probe, rollback, host, sanitizer, opt="-O2"):
    texts = {path.stem: path.read_text() for path in here.glob("*.nl")}
    bound = texts["bound-0"]
    chain = bound.replace(
        "        let prior = write_limit(lend, requested);\n        prior",
        "        let unrelated = requested;\n        let prior = write_limit(lend, requested);\n"
        "        let relayed = prior;\n        relayed")
    assert chain != bound
    rows = (("bound-0", bound, 0, (39, 171, 226)),
            ("bound-1", texts["bound-1"], 1, (53, 7, 199)),
            ("call-tail-0", texts["call-tail-0"], 0, (39, 171, 226)),
            ("call-tail-1", texts["call-tail-1"], 1, (53, 7, 199)),
            ("copy-chain", chain, 0, (39, 171, 226)))
    with TemporaryDirectory(prefix="p2208-writer-result-") as temp:
        root = Path(temp)
        for name, text, index, values in rows:
            folder = root / name
            folder.mkdir()
            code = positive(compiler, probe, host, sanitizer, opt, folder, text, index, values)
            if name == "bound-0":
                target = b"_Static_assert(UINT8_MAX == 255"
                assert code.count(target) == 1
                altered = code.replace(target, b"#undef UINT8_MAX\n#define UINT8_MAX 127\n" + target)
                contrast = folder / "incompatible-width.c"
                contrast.write_bytes(altered)
                rejected = invoke(host, "-std=c17", "-pedantic-errors", "-fsyntax-only", contrast)
                assert rejected.returncode and b"NewLang C17 requires exact 8-bit uint8_t" in rejected.stderr
                print("incompatible-width rejected")
        for name, diagnostic in (("escaping-loan-binding", "P8-EXIT-DEPENDENCY"),
                                 ("wrong-writer-actual", "P3-TYPE-MISMATCH")):
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, texts[name], diagnostic)
            checked = invoke(rollback, "reject", folder / "input.nl")
            assert checked.returncode == 0 and b"rollback=PASS artifact=NULL" in checked.stdout, checked
            print(name, diagnostic, checked.stdout.decode().strip(), "no-clobber=PASS")
        for name, text in (
            ("replace-bound-control", texts["replace-bound-control"]),
            ("unrelated-equal-caller-value",
             bound.replace("\n        prior\n", "\n        let unrelated = u8(39);\n        unrelated\n")),
            ("unrelated-equal-writer-result",
             bound.replace("    replace(target, next)\n", "    let prior = replace(target, next);\n    u8(39)\n")),
        ):
            assert text != bound
            folder = root / name
            folder.mkdir()
            emit(compiler, folder, text, False)
            print(name, "V1-BACKEND-UNSUPPORTED no-clobber=PASS")


if __name__ == "__main__":
    main(*sys.argv[1:])
