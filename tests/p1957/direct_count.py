"""Measure the immutable named-count form of the guarded byte entry."""
from argparse import ArgumentParser
from contextlib import nullcontext
from pathlib import Path
import re
import runpy
from tempfile import TemporaryDirectory

support = runpy.run_path(str(Path(__file__).with_name("run.py")))
LOCAL, FUNCTION, ARMS, only, function, branches, native, run, state = (
    support[name] for name in ("LOCAL", "FUNCTION", "ARMS", "only", "function", "branches",
                               "native", "run", "state")
)


def source(count, arm):
    return f"""fn budget_items(items: usize) -> usize {{
    if (items < usize(33)) {{ items * usize(8) }} else {{ usize(0) }}
}}

fn payload_byte(total: usize) -> u8 {{
    if (total < usize(256)) {{ {arm} }} else {{ u8(93) }}
}}

fn main() -> unit {{
    let selected = usize({count});
    let budget = budget_items(selected);
    let field = payload_byte(budget);
    let copy = field;
    return unit;
}}
"""


def observe(raw, count, copies, from_if=False, readonly=False):
    code = raw.decode("ascii")
    entry = only(rf"^int main\(void\)\n\{{\n    ({FUNCTION})\(\);\n    return 0;\n\}}$", code)
    caller = function(code, entry[1], "void", "void")
    rows = re.findall(rf"^    (?:size_t|uint8_t) ({LOCAL}) = (.+);$", caller["body"], re.M)
    if from_if:
        key, *rows = rows
        assert key[1] == f"((size_t)UINTMAX_C({1 if count == 31 else 2}))"
        choice, selected = branches(caller["body"], key[0], 2)
        assert rows[0][1] == selected
        for branch, n in (("yes", 31), ("no", 32)):
            assert choice[branch].strip() == f"{selected} = ((size_t)UINTMAX_C({n}));"
    initial, total, field, copied = rows
    if not from_if:
        assert initial[1] == f"((size_t)UINTMAX_C({count}))"
    product_id = re.fullmatch(rf"({FUNCTION})\({initial[0]}\)", total[1])[1]
    byte_id = re.fullmatch(rf"({FUNCTION})\({total[0]}\)", field[1])[1]
    assert product_id != byte_id and copied[1] == field[0]
    product = function(code, product_id, "size_t", rf"size_t (?P<formal>{LOCAL})")
    byte = function(code, byte_id, "uint8_t", rf"size_t (?P<formal>{LOCAL})")
    arithmetic, result = branches(product["body"], product["formal"], 33)
    assert arithmetic["yes"] == (
        f"        const size_t nl_product_left = {product['formal']};\n"
        "        const size_t nl_product_right = ((size_t)UINTMAX_C(8));\n"
        f"        {result} = nl_product_left * nl_product_right;\n"
    )
    assert arithmetic["no"].strip() == f"{result} = ((size_t)UINTMAX_C(0));"
    assert f"    return {result};" in product["body"]
    narrowed, byte_value = branches(byte["body"], byte["formal"], 256)
    value = f"((uint8_t){byte['formal']})"
    lets = re.findall(rf"^        uint8_t ({LOCAL}) = (.+);$", narrowed["yes"], re.M)
    assert len(lets) == copies
    for name, initializer in lets:
        assert initializer == value
        value = name
    assert narrowed["yes"].rstrip().endswith(f"{byte_value} = {value};")
    assert narrowed["no"].strip() == f"{byte_value} = ((uint8_t)UINT8_C(93));"
    assert f"    return {byte_value};" in byte["body"]

    def trace(label, names, indent="        "):
        types = ",".join("%ju" for _ in names)
        values = ", ".join(f"(uintmax_t){name}" for name in names)
        return f'{indent}printf("{label},{types}\\n", {values});\n'

    emitted = [
        (product.start("body") + arithmetic.end(arm),
         trace("product," + name, (product["formal"], result)))
        for arm, name in (("yes", "multiply"), ("no", "fallback"))
    ]
    emitted.extend(
        (byte.start("body") + narrowed.end(arm),
         trace("field," + name, (byte["formal"], byte_value)))
        for arm, name in (("yes", "cast"), ("no", "fallback"))
    )
    emitted.append((caller.start("body") + caller["body"].rindex("    return;"),
                    trace("caller", (initial[0], total[0], field[0], copied[0]), "    ")))
    if readonly:
        head = caller["body"]
        call = only(rf"^    \(void\)\(({FUNCTION})\({field[0]}\)\);$", head)
        assert head.index(f"{field[0]} =") < call.start() < head.index(f"{copied[0]} =")
        assert head.count(f"{call[1]}(") == 1
        read = function(code, call[1], "void", rf"uint8_t (?P<formal>{LOCAL})")
        actual = read["formal"]
        if f"    (void)({actual});" not in read["body"]:
            saved = only(rf"^    uint8_t ({LOCAL}) = {actual};$", read["body"])
            assert f"    (void)({saved[1]});" in read["body"]
        emitted.append((read.start("body") + read["body"].index("    return;"),
                        trace("readonly", (actual,), "    ")))
    for position, line in sorted(emitted, reverse=True):
        code = code[:position] + line + code[position:]
    total = count * 8 if count < 33 else 0
    value = total if total < 256 else 93
    reader = f"readonly,{value}\n" if readonly else ""
    expected = (
        f"product,{'multiply' if count < 33 else 'fallback'},{count},{total}\n"
        f"field,{'cast' if total < 256 else 'fallback'},{total},{value}\n"
        f"{reader}"
        f"caller,{count},{total},{value},{value}\n"
    ).encode()
    return b"#include <stdio.h>\n" + code.encode("ascii"), expected


def positive(work, text, count, copies, cli, cc, sanitizer, from_if=False, readonly=False):
    fixture = work / "input.nl"
    fixture.write_text(text)
    raw, watched = work / "raw.c", work / "observed.c"
    checked = run(work, "check", [cli, "--check", fixture], 0)
    emitted = run(work, "emit", [cli, "--emit-c17-to", raw, fixture], 0)
    assert not (checked.stdout or checked.stderr or emitted.stdout or emitted.stderr)
    native(work, cc, sanitizer, raw, b"")
    data, expected = observe(raw.read_bytes(), count, copies, from_if, readonly)
    watched.write_bytes(data)
    native(work, cc, sanitizer, watched, expected)
    print(work.name, expected.decode().strip().replace("\n", " -> "), flush=True)


def variant(work, text, cli, cc, sanitizer, check, emit, diagnostic):
    fixture = work / "input.nl"
    fixture.write_text(text)
    tag = f"[{diagnostic}]".encode()
    checked = run(work, "check", [cli, "--check", fixture], check)
    assert not checked.stdout and (tag in checked.stderr if check else not checked.stderr)
    named = work / "named"
    named.mkdir()
    old, absent = named / "old.c", named / "absent.c"
    old.write_bytes(b"/* preserved C artifact */\n")
    before = state(old)
    if not emit:
        for target in (old, absent):
            emitted = run(work, target.stem, [cli, "--emit-c17-to", target, fixture], 0)
            assert not (emitted.stdout or emitted.stderr)
        assert old.read_bytes() == absent.read_bytes()
        # No observation is modelled for a variant; the program itself runs.
        native(work, cc, sanitizer, old, b"")
        print(work.name, "original program runs", flush=True)
        return
    for target in (old, absent):
        refused = run(work, target.stem, [cli, "--emit-c17-to", target, fixture], emit)
        assert not refused.stdout and tag in refused.stderr
    assert before == state(old) and list(named.iterdir()) == [old]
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
    with nullcontext(args.raw) if args.raw else TemporaryDirectory(prefix="p1957-direct-") as temp:
        root = Path(temp)
        for count in (31, 32, 33):
            for copies, arm in enumerate(ARMS):
                work = root / f"count-{count}-copies-{copies}"
                work.mkdir()
                positive(work, source(count, arm), count, copies, args.compiler, args.cc, args.sanitizer)
        full = source(31, ARMS[0])
        reader = "fn observe(field: u8) -> unit { field; return unit; }\n\n"
        with_reader = reader + full.replace("    let copy", "    observe(field);\n    let copy")
        work = root / "third-readonly-call"
        work.mkdir()
        positive(work, with_reader, 31, 0, args.compiler, args.cc, args.sanitizer,
                 readonly=True)
        choices = {
            "equal-literal-product-actual": full.replace("budget_items(selected)", "budget_items(usize(31))"),
            "equal-literal-byte-actual": full.replace("payload_byte(budget)", "payload_byte(usize(248))"),
            "literal-selector": full.replace("{ u8(total) }", "{ u8(248) }"),
            "third-call-without-formal-read": with_reader.replace(
                "{ field; return unit; }", "{ u8(248); return unit; }"),
            "weak-guard": source(32, ARMS[0]).replace("usize(256)", "usize(257)"),
            "false-arm": full.replace("else { u8(93) }", "else { u8(total) }"),
        }
        for name, text in choices.items():
            work = root / name
            work.mkdir()
            precise = name in ("weak-guard", "false-arm")
            verdict = (3, 3, "NUMERIC-CONVERSION-PRECISION") if precise else (0, 0, "")
            variant(work, text, args.compiler, args.cc, args.sanitizer, *verdict)


if __name__ == "__main__":
    main()
