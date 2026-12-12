"""Observe the actual retired loan, original field, and outer caller value."""

import hashlib
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
support = runpy.run_path(str(here.parent / "p2208" / "run.py"))
emit, invoke, check_refusal, rewrite_body, verify_native = (
    support[name]
    for name in ("emit", "invoke", "check_refusal", "rewrite_body", "verify_native")
)


def instrument(code, ids):
    entry, helper, writer, ref, root, index, current, sibling, received, copied = ids
    ref = f"nl_local_{ref}".encode()
    target = f"nl_local_{root}.f{index}"
    neighbor = f"nl_local_{root}.f{1 - index}"

    def writer_body(body):
        store = rb"^    \*" + ref + rb" = [^;\n]+;\n"
        body, count = re.subn(
            store,
            lambda match: b"    if (" + ref + b" != p2212_target) abort();\n"
            + match[0] + b"    ++p2212_changes;\n",
            body,
            flags=re.M,
        )
        assert count == 1, body
        return body

    def helper_body(body):
        anchor = f"    (void)nl_local_{root};\n".encode()
        assert body.count(anchor) == 1 and body.count(b"    return ") == 1

        def observe_read(code, symbol, field, name):
            if symbol:
                return code, f"nl_local_{symbol}"
            statement = f"    (void){field};\n".encode()
            assert code.count(statement) == 1, (statement, code)
            capture = f"    const uint8_t {name} = {field};\n".encode()
            return code.replace(statement, capture), name

        body, current_read = observe_read(body, current, target, "p2212_current")
        body, sibling_read = observe_read(body, sibling, neighbor, "p2212_sibling")
        reads = (f'    printf("%u %u %u %u %u\\n", (unsigned){current_read}, '
                 f'(unsigned){sibling_read}, (unsigned){target}, '
                 f'(unsigned){neighbor}, p2212_changes);\n')
        return body.replace(anchor, anchor + f"    p2212_target = &{target};\n".encode()).replace(
            b"    return ", reads.encode() + b"    p2212_target = NULL;\n    return "
        )

    def entry_body(body):
        assert body.count(b"    return;\n") == 1
        trace = (f'    printf("%u %u %u\\n", (unsigned)nl_local_{received}, '
                 f'(unsigned)nl_local_{copied}, p2212_changes);\n')
        return body.replace(b"    return;\n", trace.encode() + b"    return;\n")

    code = rewrite_body(code, writer, writer_body)
    code = rewrite_body(code, helper, helper_body)
    code = rewrite_body(code, entry, entry_body)
    return (b"#include <stdio.h>\n#include <stdlib.h>\n#include <stdint.h>\n"
            b"static uint8_t *p2212_target;\nstatic unsigned p2212_changes;\n" + code)


def positive(compiler, probe, host, sanitizer, opt, folder, source, index, values):
    code = emit(compiler, folder, source, True)
    observed = invoke(probe, folder / "input.nl")
    assert observed.returncode == 0 and not observed.stderr, observed
    ids = tuple(int(value) for value in observed.stdout.split())
    assert len(ids) == 13 and ids[5] == index and ids[-3:] == values, ids
    verify_native(folder, host, sanitizer, opt, code, b"")
    old, current, sibling = values
    expected = f"{current} {sibling} {current} {sibling} 1\n{old} {old} 1\n".encode()
    verify_native(folder, host, sanitizer, opt, instrument(code, ids[:-3]), expected)
    print(folder.name, hashlib.sha256(source.encode()).hexdigest(),
          f"index={index} old={old} current={current} sibling={sibling} "
          "one-change scope-closed helper-exit caller-copy")
    return code


def main(compiler, probe, rollback, host, sanitizer, opt="-O2"):
    inputs = {path.stem: path.read_text() for path in sorted(here.glob("*.nl"))}
    bound = inputs["helper-bound-0"]
    discard = inputs["helper-discard-0"]
    bound_writer = "        let previous = change_mode(cell, u8(149));\n        previous\n"
    assert discard.count(bound_writer) == 1
    direct_writer = "        change_mode(cell, u8(149))\n"
    direct = discard.replace(bound_writer, direct_writer)
    inputs["helper-discard-direct-0"] = direct
    discard_copy = inputs["helper-discard-copy-1"]
    bound_copy = "        let displaced = update_slot(permit, desired);\n        displaced\n"
    assert discard_copy.count(bound_copy) == 1
    inputs["helper-discard-direct-1"] = discard_copy.replace(
        bound_copy, "        update_slot(permit, desired)\n"
    )
    other_helper = "    let substitute = u8(37);\n    substitute\n"
    other_writer = "    let displaced = replace(cell, incoming);\n    u8(37)\n"
    direct_other_helper = direct.replace("    displaced\n", other_helper)
    direct_other_writer = direct.replace("    replace(cell, incoming)\n", other_writer)
    assert direct_other_helper != direct and direct_other_writer != direct
    chain = bound.replace(
        "        displaced\n", "        let old = displaced;\n        // Copy the old value.\n        old\n"
    ).replace("    result\n", "    let relayed = result;\n    relayed\n")
    assert chain != bound
    inputs["copy-chain"] = chain
    with TemporaryDirectory(prefix="p2212-writer-helper-") as temp:
        root = Path(temp)
        for name, text in inputs.items():
            folder = root / name
            folder.mkdir()
            index = int(name.endswith("-1"))
            oracle = ((61, 143, 211), (83, 9, 174))[index]
            if name in ("helper-discard-0", "helper-discard-direct-0"):
                oracle = (37, 149, 202)
            code = positive(compiler, probe, host, sanitizer, opt, folder, text, index, oracle)
            if name == "helper-bound-0":
                target = b"_Static_assert(UINT8_MAX == 255"
                assert code.count(target) == 1
                incompatible = folder / "incompatible-width.c"
                incompatible.write_bytes(code.replace(
                    target, b"#undef UINT8_MAX\n#define UINT8_MAX 127\n" + target
                ))
                rejected = invoke(host, "-std=c17", "-pedantic-errors",
                                  "-fsyntax-only", incompatible)
                assert rejected.returncode and b"NewLang C17 requires exact 8-bit uint8_t" in rejected.stderr
                print("incompatible-width rejected")

        negatives = (
            ("escaping-loan-binding", bound.replace("        displaced\n",
                                                    "        permit\n"),
             "P8-EXIT-DEPENDENCY"),
            ("wrong-writer-actual", bound.replace("let desired = u8(143)",
                                                  "let desired = usize(143)"),
             "P3-TYPE-MISMATCH"),
        )
        for name, text, diagnostic in negatives:
            assert text != bound
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, text, diagnostic)
            checked = invoke(rollback, "reject", folder / "input.nl")
            assert checked.returncode == 0 and b"rollback=PASS artifact=NULL" in checked.stdout, checked
            print(name, diagnostic, checked.stdout.decode().strip(), "no-clobber=PASS")

        for name, text in (
            ("unrelated-equal-helper", bound.replace("let result = prior",
                                                     "let result = u8(61)")),
            ("unrelated-equal-loan", bound.replace("        displaced\n", "        u8(61)\n")),
            ("discard-equal-other", discard.replace("    displaced\n", "    u8(37)\n")),
            ("direct-unrelated-helper", direct_other_helper),
            ("direct-unrelated-writer", direct_other_writer),
            ("bound-unrelated-writer", discard.replace("    replace(cell, incoming)\n", other_writer)),
            ("direct-extra-change", direct.replace(
                direct_writer, "        replace(cell, u8(37));\n" + direct_writer
            )),
        ):
            assert text not in (bound, discard, direct)
            folder = root / name
            folder.mkdir()
            emit(compiler, folder, text, False)
            print(name, "V1-BACKEND-UNSUPPORTED no-clobber=PASS")

        # The earlier direct helper profile has no discard statements.
        for name, text in (("legacy-unrelated-helper", direct_other_helper),
                           ("legacy-unrelated-writer", direct_other_writer)):
            legacy = text.replace("    latch@mode;\n    latch@mask;\n", "")
            assert legacy != text
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, legacy, True)
            verify_native(folder, host, sanitizer, opt, code, b"")
            print(name, "legacy direct native PASS")


if __name__ == "__main__":
    main(*sys.argv[1:])
