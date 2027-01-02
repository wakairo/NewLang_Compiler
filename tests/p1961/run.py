"""Observe the computed byte, readonly formal, and each caller Copy."""
from argparse import ArgumentParser
from contextlib import nullcontext
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
from fixtures import variant_cases, positive_cases

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1957" / "run.py"))
only, function, branches, native, run, state = (
    support[name] for name in ("only", "function", "branches", "native", "run", "state")
)
LOCAL, FUNCTION = support["LOCAL"], support["FUNCTION"]


def observe(raw, oracle):
    code = raw.decode("ascii")
    scalar = oracle["kind"] == "scalar"
    entry = only(rf"^int main\(void\)\n\{{\n    ({FUNCTION})\(\);\n    return 0;\n\}}$", code)
    caller = function(code, entry[1], "void", "void")
    head = caller["body"]
    declarations = list(re.finditer(
        rf"^    (?:size_t|uint8_t) ({LOCAL}) = (.+);$", head, re.M
    ))
    if oracle.get("direct_count"):
        count, *declarations = declarations
        assert count[2] == f"((size_t)UINTMAX_C({oracle['records']}))"
    else:
        route, count, *declarations = declarations
        assert route[2] == f"((size_t)UINTMAX_C({oracle['key']}))"
        count_choice, count_if = branches(head, route[1], 2)
        assert count[2] == count_if
        assert count_choice["yes"].strip() == f"{count_if} = ((size_t)UINTMAX_C(3));"
        assert count_choice["no"].strip() == f"{count_if} = ((size_t)UINTMAX_C(4));"
    total, field, *suffix = declarations
    product_id = re.fullmatch(rf"({FUNCTION})\({count[1]}\)", total[2])[1]
    selector_id = re.fullmatch(rf"({FUNCTION})\({total[1]}\)", field[2])[1]

    actual = field[1]
    if oracle["alias"]:
        alias, *suffix = suffix
        assert alias[2] == actual
        actual = alias[1]
    if scalar:
        result, observed, original = suffix
        reader_id = re.fullmatch(rf"({FUNCTION})\({actual}\)", result[2])[1]
        assert observed[2] == result[1] and original[2] == field[1]
        assert observed[1] != original[1] and result[1] != field[1]
        uses = (observed[1], original[1])
    else:
        original, = suffix
        call = only(rf"^    \(void\)\(({FUNCTION})\({actual}\)\);$", head)
        assert field.end() < call.start() < original.start() and original[2] == field[1]
        reader_id = call[1]
        uses = (original[1],)
    assert len({product_id, selector_id, reader_id}) == 3
    assert head.count(f"{reader_id}(") == 1

    product = function(code, product_id, "size_t", rf"size_t (?P<formal>{LOCAL})")
    selector = function(code, selector_id, "uint8_t", rf"size_t (?P<formal>{LOCAL})")
    read = function(code, reader_id, "uint8_t" if scalar else "void",
                    rf"uint8_t (?P<formal>{LOCAL})")
    saved = only(rf"^    uint8_t ({LOCAL}) = {read['formal']};$", read["body"])
    last = f"    return {saved[1]};" if scalar else "    return;"
    if not scalar:
        assert f"    (void)({saved[1]});" in read["body"]

    multiplied, product_value = branches(product["body"], product["formal"], 1024)
    assert multiplied["yes"] == (
        f"        const size_t nl_product_left = {product['formal']};\n"
        "        const size_t nl_product_right = ((size_t)UINTMAX_C(64));\n"
        f"        {product_value} = nl_product_left * nl_product_right;\n"
    )
    assert multiplied["no"].strip() == f"{product_value} = ((size_t)UINTMAX_C(0));"
    assert f"    return {product_value};" in product["body"]
    narrowed, byte = branches(selector["body"], selector["formal"], 256)
    use = f"((uint8_t){selector['formal']})"
    copies = re.findall(rf"^        uint8_t ({LOCAL}) = (.+);$", narrowed["yes"], re.M)
    assert len(copies) == {"direct": 0, "bound": 1, "copied": 2}[oracle["form"]]
    for name, initializer in copies:
        assert initializer == use
        use = name
    assert narrowed["yes"].rstrip().endswith(f"{byte} = {use};")
    assert narrowed["no"].strip() == f"{byte} = ((uint8_t)UINT8_C(173));"
    assert f"    return {byte};" in selector["body"]

    def trace(label, names, indent="    "):
        conversions = ",".join("%ju" for _ in names)
        values = ", ".join(f"(uintmax_t){name}" for name in names)
        return f'{indent}printf("{label},{conversions}\\n", {values});\n'

    insertions = [
        (product.start("body") + multiplied.end("yes"),
         trace("product", (product["formal"], product_value), "        ")),
        (selector.start("body") + narrowed.end("yes"),
         trace("byte,cast", (selector["formal"], byte), "        ")),
        (selector.start("body") + narrowed.end("no"),
         trace("byte,fallback", (selector["formal"], byte), "        ")),
        (read.start("body") + read["body"].index(last),
         trace("scalar" if scalar else "unit", (read["formal"], saved[1]))),
        (caller.start("body") + head.rindex("    return;"),
         trace("caller", (count[1], total[1], field[1], *uses))),
    ]
    for position, line in sorted(insertions, reverse=True):
        code = code[:position] + line + code[position:]
    records, total, byte = (oracle[label] for label in ("records", "total", "byte"))
    suffix = f",{byte}" if scalar else ""
    expected = (
        f"product,{records},{total}\n"
        f"byte,{oracle['branch']},{total},{byte}\n"
        f"{oracle['kind']},{byte},{byte}\n"
        f"caller,{records},{total},{byte},{byte}{suffix}\n"
    ).encode("ascii")
    return b"#include <stdio.h>\n" + code.encode("ascii"), expected


def positive(work, text, oracle, compiler, cc, sanitizer):
    source = work / "input.nl"
    source.write_text(text)
    raw, watched = work / "raw.c", work / "observed.c"
    checked = run(work, "check", [compiler, "--check", source], 0)
    assert not (checked.stdout or checked.stderr)
    emitted = run(work, "emit", [compiler, "--emit-c17-to", raw, source], 0)
    assert not (emitted.stdout or emitted.stderr)
    native(work, cc, sanitizer, raw, b"")
    data, expected = observe(raw.read_bytes(), oracle)
    watched.write_bytes(data)
    native(work, cc, sanitizer, watched, expected)
    print(work.name, expected.decode().strip().replace("\n", " -> "), flush=True)


def variant(work, text, verdict, compiler, cc, sanitizer):
    source = work / "input.nl"
    source.write_text(text)
    check, emit, diagnostic = verdict
    tag = f"[{diagnostic}]".encode()
    checked = run(work, "check", [compiler, "--check", source], check)
    assert not checked.stdout and (tag in checked.stderr if check else not checked.stderr)
    named = work / "named"
    named.mkdir()
    old, absent = named / "old.c", named / "absent.c"
    old.write_bytes(b"/* prior complete artifact */\n")
    before = state(old)
    if not emit:
        for target in (old, absent):
            emitted = run(work, target.stem, [compiler, "--emit-c17-to", target, source], 0)
            assert not (emitted.stdout or emitted.stderr)
        assert old.read_bytes() == absent.read_bytes()
        # No observation is modelled for a variant; the program itself runs.
        native(work, cc, sanitizer, old, b"")
        print(work.name, "original program runs", flush=True)
        return
    for target in (old, absent):
        refused = run(work, target.stem, [compiler, "--emit-c17-to", target, source], emit)
        assert not refused.stdout and tag in refused.stderr
    assert state(old) == before and list(named.iterdir()) == [old]
    print(work.name, check, emit, diagnostic, "outputs preserved", flush=True)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("compiler")
    parser.add_argument("cc")
    parser.add_argument("sanitizer")
    parser.add_argument("--raw", type=Path)
    args = parser.parse_args()
    if args.raw:
        args.raw.mkdir()
    with nullcontext(args.raw) if args.raw else TemporaryDirectory(prefix="p1961-byte-") as temp:
        root, mine = Path(temp), turns()
        for direct_count in (False, True):
            for name, text, oracle in positive_cases(direct_count):
                if not mine():
                    continue
                work = root / name
                work.mkdir()
                positive(work, text, oracle, args.compiler, args.cc, args.sanitizer)
            for name, text, verdict in variant_cases(direct_count):
                if not mine():
                    continue
                work = root / name
                work.mkdir()
                variant(work, text, verdict, args.compiler, args.cc, args.sanitizer)


if __name__ == "__main__":
    main()
