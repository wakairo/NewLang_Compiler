"""Keep the Array4 source-issued child, emitted operand and native evidence aligned."""
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parent
support = runpy.run_path(str(root.parent / "p1984" / "run.py"))
emit, invoke, native = (support[key] for key in ("emit", "invoke", "native"))


def changed(text, old, new):
    assert text.count(old) == 1
    return text.replace(old, new)


def discarded_match(text):
    text = changed(text, "        let selected = match ", "        match ")
    return changed(text, "        selected;\n", "")


def passive(code, symbol, index, other, selected=None):
    pattern = rb"^        const (nl_option_\d+) nl_array4_copy = ([^;]+);$"
    matches = list(re.finditer(pattern, code, re.M))
    assert len(matches) == 1
    operation = matches[0]
    element, emitted_operand = (value.decode() for value in operation.groups())
    assert emitted_operand == f"nl_array4_loan[{index}]"
    expected = f"nl_local_{symbol}"
    checks = [f"actual != &{expected}[{index}]",
              f"sizeof(*actual) != sizeof({expected}[0])"]
    if other:
        checks.append(f"actual == &nl_local_{other}[{index}]")
    replacement = f"""        const {element} *const actual = &({emitted_operand});
        if ({" || ".join(checks)}) abort();
        if ((size_t)(actual - {expected}) != {index}) abort();
        const {element} nl_array4_copy = *actual;
        if (nl_array4_copy.tag != NL_ARRAY4_NONE) abort();
        puts("actual operand verified");"""
    derivative = code[:operation.start()] + replacement.encode() + code[operation.end():]
    if selected is not None:
        marker = b"        (void)nl_array4_match;"
        assert derivative.count(marker) == 1
        derivative = derivative.replace(marker, f"""        if (nl_array4_match != {selected}) abort();
        printf("matched %u\\n", (unsigned)nl_array4_match);""".encode())
    return b"#include <stdio.h>\n#include <stdlib.h>\n" + derivative


def refused(compiler, folder, text, diagnostic):
    path = folder / "rejected.nl"
    path.write_text(text)
    saved = folder / "existing.c"
    absent = folder / "absent.c"
    sentinel = b"existing complete output\n"
    saved.write_bytes(sentinel)
    before = saved.stat()
    for args in (("--check", path), (path,), ("--emit-c17-to", saved, path),
                 ("--emit-c17-to", absent, path)):
        result = invoke(compiler, *args)
        assert result.returncode == 3 and not result.stdout and diagnostic.encode() in result.stderr, result
    after = saved.stat()
    assert saved.read_bytes() == sentinel and not absent.exists()
    assert (after.st_ino, after.st_mtime_ns, after.st_ctime_ns) == (
        before.st_ino, before.st_mtime_ns, before.st_ctime_ns)
    print(folder.name, diagnostic, "output preserved")


def main(compiler, probe, faults, host, sanitizer):
    source = (root / "two.nl").read_text()
    one_original = re.sub(r"    let tx_slots = .*?    };\n", "", source, flags=re.S)
    cases = (
        ("rx1", source, 0, 1, 2, None),
        ("rx3", changed(source, "usize(1)", "usize(3)"), 0, 3, 2, None),
        ("tx1", changed(source, "loan_read(rx_slots)", "loan_read(tx_slots)"), 1, 1, 1, None),
        ("single", one_original.replace("rx_slots", "queue").replace("window", "borrowed"), 0, 1, 0, None),
    )
    none = "            None => { u8(23) },\n"
    some = "            Some(payload) => { payload },\n"
    read = "        read(array_element(window, usize(1)));"
    named = f"""        let selected = match read(array_element(window, usize(1))) {{
{none}{some}        }};
        selected;"""
    match = changed(source, read, named)
    cases += (
        ("match-rx1", match, 0, 1, 2, 23),
        ("match-rx3", match.replace("usize(1)", "usize(3)").replace("u8(23)", "u8(255)"),
         0, 3, 2, 255),
        ("match-tx1", match.replace("loan_read(rx_slots)", "loan_read(tx_slots)").replace("u8(23)", "u8(7)"),
         1, 1, 1, 7),
        ("match-reverse", changed(match, none + some, some + none).replace("u8(23)", "u8(0)"),
         0, 1, 2, 0),
        ("match-single", changed(one_original, read, named), 0, 1, 0, 23),
        ("match-swapped", changed(match, none + some, some + none), 0, 1, 2, 23),
    )
    twins = [("match-rx1", "match-swapped")]
    inner_unit = "        unit\n"
    variants = []
    for name, text, *expected in cases:
        implicit = changed(text, inner_unit, "")
        variants.append((name + "-implicit", implicit, *expected))
        twins.append((name, name + "-implicit"))
        if expected[-1] is not None:
            for suffix, source_form in (("-discard", text), ("-discard-implicit", implicit)):
                variants.append((name + suffix, discarded_match(source_form), *expected))
                twins.append((name, name + suffix))
    # A use outside the historical projection shape reaches ordinary
    # lookup, where the unresolved legacy callee is rejected.
    rejects = (
        ("bounds", "usize(1)", "usize(4)", "ARRAY4-INDEX-BOUNDS"),
        ("index-type", "usize(1)", "u8(1)", "ARRAY4-INDEX-TYPE"),
        ("parent-type", "array_element(window,", "array_element(u8(9),", "ARRAY4-PARENT-TYPE"),
        ("nonliteral", "usize(1)", "usize(0) + usize(1)", "ARRAY4-INDEX-PROFILE"),
        ("literal-range", "usize(1)", "usize(184467440737095516160)", "USIZE-LITERAL-RANGE"),
        ("shadow-read", "let tx_slots =", "let read =", "P3-UNKNOWN-CALLEE"),
        ("shadow-element", "let tx_slots =", "let array_element =", "P3-UNKNOWN-CALLEE"),
        ("twice", "        unit\n",
         "        read(array_element(window, usize(1)));\n        unit\n", "P3-UNKNOWN-CALLEE"),
    )
    with TemporaryDirectory(prefix="p2045-array4-") as temp:
        temp = Path(temp)
        roots = {}
        programs = {}
        for name, text, original, index, other, selected in (*cases, *variants):
            folder = temp / name
            folder.mkdir()
            code = emit(compiler, folder, text, True)
            observed = invoke(probe, folder / "input.nl", str(original), str(index))
            assert observed.returncode == 0 and not observed.stderr, observed
            symbol, actual, parent, child, incarnation = map(int, observed.stdout.split(b","))
            assert symbol == original + 1 and actual == index
            roots[name] = parent, child, incarnation
            programs[name] = code
            native(folder, host, sanitizer, code, b"")
            # Verify the typed lvalue using the host's full Option stride.
            derivative = passive(code, symbol, index, other, selected)
            trace = b"actual operand verified\n"
            if selected is not None:
                trace += f"matched {selected}\n".encode()
            native(folder, host, sanitizer, derivative, trace)
            print(name, "original/index/child", symbol, index, child, "match", selected)
        assert roots["rx1"][0] == roots["rx3"][0] != roots["tx1"][0]
        assert len({roots[name][1:] for name in ("rx1", "rx3", "tx1")}) == 3
        for name in ("rx1", "rx3", "tx1"):
            assert roots[f"match-{name}"] == roots[name]
        for original, twin in twins:
            assert roots[twin] == roots[original] and programs[twin] == programs[original], twin
        print(len(twins), "canonical twins emitted identical C17 and read the same place")
        for name, old, new, diagnostic in rejects:
            folder = temp / name
            folder.mkdir()
            refused(compiler, folder, changed(source, old, new), diagnostic)
        for name, old, new, diagnostic in (
            ("missing-some", some, "", "P6-EXHAUSTIVENESS"),
            ("duplicate-none", some, none, "P6-EXHAUSTIVENESS"),
            ("no-payload", "Some(payload)", "Some", "P6-PATTERN-SHAPE"),
            ("wrong-payload", "{ payload }", "{ unavailable }", "P3-UNKNOWN-BINDING"),
            ("wrong-none-type", "u8(23)", "usize(23)", "ARRAY4-MATCH-PROFILE"),
            ("none-range", "u8(23)", "u8(256)", "V1-U8-LITERAL-RANGE"),
            ("match-bounds", "usize(1)", "usize(4)", "ARRAY4-INDEX-BOUNDS"),
            ("unrelated-use", "        selected;", "        tx_slots;", "P3-UNKNOWN-CALLEE"),
        ):
            folder = temp / name
            folder.mkdir()
            refused(compiler, folder, changed(match, old, new), diagnostic)
        discarded = discarded_match(changed(match, inner_unit, ""))
        additional_rejects = (
            ("discard-missing-some", discarded, some, "", "P6-EXHAUSTIVENESS"),
            ("discard-wrong-payload", discarded, "{ payload }", "{ unavailable }", "P3-UNKNOWN-BINDING"),
            ("discard-wrong-type", discarded, "u8(23)", "usize(23)", "ARRAY4-MATCH-PROFILE"),
            ("discard-extra-item", discarded, "        };\n", "        };\n" + read + "\n", "P3-UNKNOWN-CALLEE"),
            ("match-loan-tail", discarded, "        };\n", "        }\n", "P3-UNKNOWN-CALLEE"),
            ("outer-no-tail", source, "\n    unit\n}\n", "\n}\n", "P3-UNKNOWN-CALLEE"),
        )
        for name, candidate, old, new, diagnostic in additional_rejects:
            folder = temp / name
            folder.mkdir()
            refused(compiler, folder, changed(candidate, old, new), diagnostic)
        for name in ("rx1", "match-rx1", "rx1-implicit", "match-rx1-implicit",
                     "match-rx1-discard", "match-rx1-discard-implicit"):
            target = temp / f"fault-{name}.c"
            fault = invoke(faults, temp / name / "input.nl", target)
            assert fault.returncode == 0, fault
            assert b"preserved/cleanup; recovery=PASS" in fault.stdout
            assert target.read_bytes() == (temp / name / "existing.c").read_bytes()
            print(name, fault.stdout.decode().strip())


if __name__ == "__main__":
    main(*sys.argv[1:])
