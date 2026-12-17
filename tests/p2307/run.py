"""Observe the owned Change and the executed left-to-right old values."""

from contextlib import nullcontext
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
CONTRACTS = runpy.run_path(str(HERE.parent / "p2304" / "run.py"))
SUPPORT = CONTRACTS["SUPPORT"]
success, run, native = (SUPPORT[name] for name in ("success", "run", "native"))
MODES = (("default", ()), ("check", ("--contracts=check",)),
         ("assume", ("--contracts=assume",)))


def observe(code, owned, transitions, results, actuals):
    functions, names = SUPPORT["checked_names"](owned)
    if actuals:
        check = " || ".join(f"{names['select', name]} != {value}"
                            for name, value in actuals.items())
        pattern = rf"(static \w+ nl_fn_{functions['select']}\([^;\n]*\)\n\{{\n)"
        code, count = re.subn(pattern, rf"\g<1>    if ({check}) abort();\n", code)
        assert count == 1

    changes = re.compile(r"^( +)\*(nl_local_\d+) = nl_incoming_(\d+);\n", re.M)
    assert len(changes.findall(code)) == len(transitions)
    sites = iter(enumerate(transitions, 1))

    def watch(match):
        number, (name, projection, old, new) = next(sites)
        indent, ref, operation = match.groups()
        place = names["main", name] + projection
        return (f"{indent}if (++changes != {number} || {ref} != &{place} ||\n"
                f"{indent}    nl_replace_old_{operation} != {old} || "
                f"nl_incoming_{operation} != {new}) abort();\n" + match[0])

    code = changes.sub(watch, code)
    values = " || ".join(f"{names['main', name]} != {value}"
                         for name, value in results.items())
    return ("#include <stdlib.h>\nstatic unsigned changes;\n" +
            SUPPORT["insert_main"](code, functions["main"], [("exit",
                f"    if (changes != {len(transitions)} || {values}) abort();")])).encode()


def positive(raw, source, compiler, observer, host, sanitizer,
             transitions, results, actuals=None, asserts=False):
    owned = success(raw, "owned", observer, source)
    writes = re.findall(rb"^root-write (\w+) (\d+) (\d+)$", owned, re.M)
    assert writes == [(name.encode(), str(old).encode(), str(new).encode())
                      for name, projection, old, new in transitions if not projection], owned
    default = None
    for mode, flags in MODES:
        assert not success(raw, mode + "-check", compiler, *flags, "--check", source)
        generated = success(raw, mode + "-emit", compiler, *flags, source)
        named = raw / (mode + "-named.c")
        assert not success(raw, mode + "-named", compiler, *flags, "--emit-c17-to",
                           named, source)
        assert generated and named.read_bytes() == generated
        assert (b"NewLang: assertion failed" in generated) == (asserts and mode != "assume")
        if mode == "default":
            default = generated
        elif mode == "check" or not asserts:
            assert default == generated
        if mode != "check":  # Native coverage is shared only after byte equality.
            native(raw, source, host, sanitizer, mode + "-pristine", generated, b"")
            native(raw, source, host, sanitizer, mode + "-observed",
                   observe(generated.decode(), owned, transitions, results, actuals), b"")


def main(compiler, observer, host, sanitizer, output=None):
    ordered = (HERE / "ordered-usize.nl").read_text()
    single = (HERE / "single-u8.nl").read_text()
    field = (HERE / "with-field.nl").read_text()
    sequence = [("storage", "", 49, 7), ("storage", "", 7, 20)]
    results = {"returned": 7, "current": 20, "other": 81}
    actuals = {"first": 49, "second": 7}
    isolated = [("byte_cell", "", 33, 9)]
    isolated_result = {"earlier": 33, "current": 9}
    guarded = ordered.replace("    returned;\n", "    assert(returned != usize(0));\n"
                              "    let quotient = usize(49) / returned;\n"
                              "    quotient;\n    returned;\n")
    scope = nullcontext(output) if output else TemporaryDirectory(prefix="p2307-")
    with scope as directory:
        root = Path(directory).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, text, changes, values, call, asserts in (
                ("ordered-usize", ordered, sequence, results, actuals, False),
                ("ordered-u8", ordered.replace("usize", "u8"), sequence, results, actuals, False),
                ("single-u8", single, isolated, isolated_result, None, False),
                ("single-usize-alias", single.replace("u8", "usize").replace(
                    "let prior = replace(slot,", "let alias = slot;\n        let prior = replace(alias,"),
                 isolated, isolated_result, None, False),
                ("field", field, [("pair", ".f0", 5, 7)],
                 {"old": 5, "current": 7, "sibling": 12}, None, False),
                ("guarded", guarded, sequence, {**results, "quotient": 7}, actuals, True)):
            raw = root / name
            raw.mkdir()
            source = raw / "source.nl"
            source.write_text(text)
            positive(raw, source, compiler, observer, host, sanitizer, changes, values, call, asserts)
            print(name, "owned / C17 / native PASS", flush=True)

        for name, text, error in (
                ("wrong-mode", single.replace("loan_write", "loan_read"), b"P3-TYPE-MISMATCH"),
                ("wrong-type", ordered.replace("replace(slot, usize(7))", "replace(slot, u8(7))"),
                 b"P3-TYPE-MISMATCH"),
                ("shadowed-replace", ordered.replace("    let returned", "    let replace = usize(6);\n"
                                                    "    let returned"), b"P3-NOT-CALLABLE"),
                ("shadowed-u8-replace", single.replace("    let earlier", "    let replace = u8(6);\n"
                                                      "    let earlier"), b"P3-NOT-CALLABLE"),
                ("escaping-ref", single.replace("u8", "usize").replace("        prior\n",
                    "        prior;\n        slot\n"), b"P8-EXIT-DEPENDENCY"),
                ("ended-binder", single.replace("    let current", "    replace(slot, u8(11));\n"
                                               "    let current"), b"P3-UNKNOWN-BINDING"),
                ("unavailable", "fn main() -> unit { { let cell = usize(3); unit }; "
                 "loan_write(cell) { |w| replace(w, usize(7)); unit }; unit }\n", b"P3-UNKNOWN-BINDING"),
                ("stale-incarnation", "fn main() -> unit { let p = { let cell = usize(7); "
                 "loan_write(cell) { |w| ptr_from_ref(w) } }; "
                 "loan_read_ptr(p) { |r| unit }; unit }\n", b"P3-STALE-POINTER"),
                ("different-value", guarded.replace("usize(20)", "usize(0)").replace(
                    "usize(49) / returned", "usize(49) / current"), b"USIZE-DIVISION-ZERO")):
            raw = root / name
            raw.mkdir()
            source = raw / "source.nl"
            source.write_text(text)
            for mode, flags in MODES:
                slot = raw / mode
                slot.mkdir()
                checked = run(slot, "check", compiler, *flags, "--check", source)
                assert checked.returncode == 3 and not checked.stdout and error in checked.stderr, checked
                CONTRACTS["assert_preserved"](slot, compiler, source, flags, 3, error)
            print(name, "CHECK rejection / output preservation PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
