"""Run real source/CHECK, owned, strict C17, and rollback controls."""
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory

from cases import negative, positive

annotate = runpy.run_path(
    str(Path(__file__).resolve().parent.parent / "p2032" / "observer.py")
)["annotated"]

PRODUCT_POSITIVES = {
    "named_wide": b"300,19,300,19,300\n",
    "calculated_wide": b"19,300,19,300\n",
    "later_arithmetic": b"19,300,19,301\n",
    "third_original": b"173,173,73,73,513,73,513\n",
}

RAW = os.environ.get("P2127_RAW")
RAW = Path(RAW) if RAW else None


def run(label, *argv, status=0):
    argv = [str(x) for x in argv]
    result = subprocess.run(argv, capture_output=True, timeout=60)
    if RAW:
        root = RAW / label
        root.parent.mkdir(parents=True, exist_ok=True)
        root.with_suffix(".json").write_text(json.dumps({
            "argv": argv, "status": result.returncode,
        }) + "\n")
        root.with_suffix(".stdout").write_bytes(result.stdout)
        root.with_suffix(".stderr").write_bytes(result.stderr)
    assert result.returncode == status, (argv, result.returncode, result.stderr)
    return result


def read_owned(stdout, case, abi):
    lines = stdout.decode().splitlines()
    assert lines.pop(0).split() == ["target", *map(str, abi)]
    originals = []
    fields = []
    receivers = []
    copies = []
    pattern = None
    for line in lines:
        word, *items = line.split()
        if word == "original":
            originals.append((*map(int, items[:-1]), items[-1]))
            fields.append([])
        elif word == "field":
            index, id, kind, value, child, offset = items
            fields[-1].append((int(index), int(id), kind, int(value),
                               int(child), int(offset)))
        elif word == "pattern":
            assert pattern is None
            pattern = tuple(map(int, items))
        elif word == "receiver":
            index, symbol, kind, value = items
            receivers.append((int(index), int(symbol), kind, int(value)))
        elif word == "copy":
            src, dest, kind, value = items
            copies.append((int(src), int(dest), kind, int(value)))
        else:
            raise AssertionError(line)
    assert len(originals) == len(case.originals)
    assert len({x[1] for x in originals}) == len(originals)
    assert len({x[2] for x in originals}) == len(originals)
    assert len({x[3] for x in originals}) == len(originals)
    assert len({field[4] for row in fields for field in row}) == 2 * len(originals)
    assert len({x[0] for x in originals}) == len({x[-1] for x in originals})
    for i, row in enumerate(fields):
        assert tuple(field[0] for field in row) == case.initializer_order[i]
        matched = case.originals[i]
        assert {index: (kind, value) for index, _, kind, value, _, _ in row} == dict(enumerate(matched))
        assert originals[i][-1] == next((k for k, _ in matched if k != "u8"), "u8")
    node, selected, type_id, original, copied_package = pattern
    chosen = originals[case.selected]
    assert (type_id, selected, original) == (chosen[0], chosen[1], chosen[3])
    assert copied_package != original
    assert tuple(r[0] for r in receivers) == case.pattern_order
    assert [(r[2], r[3]) for r in receivers] == [
        case.originals[case.selected][i] for i in case.pattern_order
    ]
    assert sorted((x[0], x[2], x[3]) for x in copies) == sorted(
        (r[1], r[2], r[3]) for r in receivers
    )
    return originals, fields, node, receivers, copies


def carriers(code):
    """The ordinary body names a member and a pattern of its own, and constructs a temporary first."""
    ordinary = "nl_product_" in code
    return ("nl_member", "nl_pattern", True) if ordinary else ("nl_field_value", "nl_destructure", False)


def passive_observer(code, owned):
    originals, fields, pattern, receivers, copies = owned
    member, matched, ordinary = carriers(code)
    inserts = {}

    def unique(text):
        assert code.count(text) == 1, text
        return code.index(text) + len(text)

    def assertion(after, expr):
        assert after not in inserts
        inserts[after] = f"\n    assert({expr});"

    def c_type(kind):
        return "size_t" if kind == "usize" else "uint8_t"

    def number(value):
        return f"UINTMAX_C({value})"

    for (type_id, symbol, _, _, size, align, _), row in zip(originals, fields):
        assert f"sizeof(nl_type_{type_id}) == {size} && _Alignof(nl_type_{type_id}) == {align}" in code
        staged = []
        for index, id, kind, value, _, offset in row:
            assert f"offsetof(nl_type_{type_id}, f{index}) == {offset}" in code
            match = re.search(rf"const {c_type(kind)} {member}_{id} = [^;]+;", code)
            assert match, (id, kind, code)
            staged.append(match.end())
            assertion(match.end(), f"{member}_{id} == {number(value)}")
        object_values = "".join(f".f{i} = {member}_{n}, " for i, n, *_ in row)
        held = f"const nl_type_{type_id} nl_local_{symbol} = "
        if ordinary:
            made = re.findall(rf"const nl_type_{type_id} (nl_product_\d+) = "
                              + re.escape(f"{{ {object_values}}};"), code)
            assert len(made) == 1
            end = unique(held + made[0] + ";")
        else:
            end = unique(f"{held}{{ {object_values}}};")
        assert staged[0] < staged[1] < end
        assertion(end, " && ".join(f"nl_local_{symbol}.f{i} == {number(value)}"
                                   for i, _, _, value, _, _ in row))
    for index, symbol, kind, value in receivers:
        end = unique(f"const {c_type(kind)} nl_local_{symbol} = {matched}_{pattern}.f{index};")
        assertion(end, f"nl_local_{symbol} == {number(value)}")
    for src, dest, kind, value in copies:
        end = unique(f"const {c_type(kind)} nl_local_{dest} = nl_local_{src};")
        assertion(end, f"nl_local_{dest} == {number(value)}")
    for end, addition in sorted(inserts.items(), reverse=True):
        code = code[:end] + addition + code[end:]
    return "#include <assert.h>\n" + code


def retained(path):
    info = path.stat()
    return path.read_bytes(), info.st_ino, info.st_mtime_ns, info.st_ctime_ns


def check_cases(root, compiler, probe, host, sanitizer):
    strict = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    if sanitizer != "none":
        strict += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                   "-fno-omit-frame-pointer"]
    abi = tuple(map(int, run("abi", probe, "abi").stdout.split()))
    size, align, maximum = abi
    for case in positive(maximum):
        directory = root / case.name
        directory.mkdir()
        prefix = case.name
        source = directory / "checked.nl"
        source.write_text(case.text)
        checked = run(f"{prefix}/check", compiler, "--check", source)
        assert not checked.stdout and not checked.stderr
        owned = read_owned(run(f"{prefix}/owned", probe, "observe", source).stdout,
                           case, abi)
        generated = run(f"{prefix}/c17", compiler, source)
        assert not generated.stderr
        text = generated.stdout.decode()
        assert f"SIZE_MAX == UINTMAX_C({maximum})" in text
        assert f"sizeof(size_t) == {size}" in text
        assert f"_Alignof(size_t) == {align}" in text
        type_id, symbol, *_ = owned[0][case.selected]
        assert f"const nl_type_{type_id} {carriers(text)[1]}_{owned[2]} = nl_local_{symbol};" in text

        pristine = directory / "pristine.c"
        run(f"{prefix}/named", compiler, "--emit-c17-to", pristine, source)
        assert pristine.read_bytes() == generated.stdout
        observer = directory / "observer.c"
        observer.write_text(passive_observer(text, owned))
        if RAW:
            (RAW / prefix / "observer.c").write_bytes(observer.read_bytes())
        executable = directory / "program"
        for opt in ("-O0", "-O2"):
            for carrier in (pristine, observer):
                trial = f"{prefix}/{carrier.stem}-{opt[1:]}"
                run(f"{trial}-compile", host, *strict, opt, carrier, "-o", executable)
                result = run(f"{trial}-run", executable)
                assert not result.stdout and not result.stderr
        print(case.name, "typed Copy", owned[4], flush=True)

    for name, text, code in negative(maximum):
        source = root / f"{name}.nl"
        source.write_text(text)
        existing = root / f"{name}.c"
        absent = root / f"{name}-absent.c"
        existing.write_bytes(b"prior verified output\n")
        before = retained(existing)
        # Keep the old inputs. §16.4 selects exact initializer expressions
        # and later uses of the copied fields in the ordinary product path.
        if name in PRODUCT_POSITIVES:
            checked = run(f"{name}/check", compiler, "--check", source)
            assert not checked.stdout and not checked.stderr
            code = run(f"{name}/c17", compiler, source).stdout
            run(f"{name}/named", compiler, "--emit-c17-to", existing, source)
            assert existing.read_bytes() == code
            assert b"sizeof(size_t)" in code and b"_Alignof(size_t)" in code
            observer = root / f"{name}-observer.c"
            observer.write_bytes(annotate(code, (b"uint8_t", b"size_t")))
            for opt in ("-O0", "-O2"):
                binary = root / name
                run(f"{name}/native{opt}", host, *strict, opt, observer, "-o", binary)
                result = run(f"{name}/run{opt}", binary)
                assert result.stdout == PRODUCT_POSITIVES[name] and not result.stderr
            continue
        if name == "additional_pattern":
            code = "P5-DUPLICATE-BINDING"
        for phase, args in (("check", ["--check"]), ("c17", []),
                            ("named", ["--emit-c17-to", existing]),
                            ("absent", ["--emit-c17-to", absent])):
            result = run(f"{name}/{phase}", compiler, *args, source, status=3)
            assert not result.stdout and f"[{code}]".encode() in result.stderr
        assert retained(existing) == before and not absent.exists()
        assert not list(root.glob("*.tmp.*"))
        print(name, code, "output preserved", flush=True)

    equal = root / "equal_values_separate_places" / "checked.nl"
    identity = run("identity", probe, "identity", equal)
    print(identity.stdout.decode().strip(), flush=True)
    faults = root / "faults"
    faults.mkdir()
    output = faults / "staged.c"
    mixed = root / "mixed_byte_read_wide"
    reached = run("named-faults", probe, "named-faults", mixed / "checked.nl", faults, output)
    assert output.read_bytes() == (mixed / "pristine.c").read_bytes()
    print(reached.stdout.decode().strip(), flush=True)

    generated = (root / "single" / "pristine.c").read_text()
    for name, old, changed, message in (
        ("range", f"SIZE_MAX == UINTMAX_C({maximum})",
         f"SIZE_MAX == UINTMAX_C({maximum - 1})", "NewLang usize target mismatch"),
        ("size", f"sizeof(size_t) == {size}", f"sizeof(size_t) == {size + 1}",
         "NewLang usize target size"),
        ("alignment", f"_Alignof(size_t) == {align}", f"_Alignof(size_t) == {align + 1}",
         "NewLang usize target alignment"),
        ("field-offset", "f0) == 0", "f0) == 1", "NewLang nominal field layout"),
    ):
        assert generated.count(old) == 1
        changed_source = root / f"wrong-{name}.c"
        changed_source.write_text(generated.replace(old, changed))
        object_file = root / f"wrong-{name}.o"
        result = run(f"wrong-target/{name}", host, *strict, "-c", changed_source,
                     "-o", object_file, status=1)
        assert message.encode() in result.stderr and not object_file.exists()
        print(name, "C17 mismatch refused", flush=True)


if __name__ == "__main__":
    with TemporaryDirectory(prefix="p2127-native-") as location:
        check_cases(Path(location), *sys.argv[1:])
