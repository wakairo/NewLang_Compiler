"""Measure source, checked ownership and the executed serial staging path."""
from contextlib import nullcontext
from hashlib import sha256
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
FROZEN = {
    "serial_rate_guard.pank": "dce34794d7bd261f1fb8a0e83d5526703bb95209b3671a62ee245ac00a770075",
    "serial_rate_named_clock.pank": "ca4e019ed24275a860f778f8ea0387ec2e837db06905461fba8e3f2a3a2b3b3c",
    "serial_rate_oracle.txt": "07ebcd4e7da952a48db54c3c6acb44f1d1e179a0d5a5f4603c1507bf22c9d21e",
}
GUARD = """    if (rate == usize(0)) {
        return SerialStage { plan: plan, status: u8(2), ticket: ticket };
    } else {
        unit
    };
"""
EXPECTED = b"staged 0 312 2 41\nbusy 1 625 2 42\nzero 2 625 2 43\ncaller 625 2\n"


def run(raw, label, *command):
    command = list(map(str, command))
    p = subprocess.run(command, capture_output=True, timeout=80)
    (raw / (label + ".stdout")).write_bytes(p.stdout)
    (raw / (label + ".stderr")).write_bytes(p.stderr)
    (raw / (label + ".status")).write_text(f"{p.returncode}\n")
    return p


def success(raw, label, *command):
    p = run(raw, label, *command)
    assert not p.returncode and not p.stderr, (command, p)
    return p.stdout


def check_refusal(raw, compiler, source, diagnostic, *, check_status=3):
    existing = raw / "existing.c"
    absent = raw / "absent.c"
    sentinel = b"complete prior C output\x00\xff\n"
    emit_status = 4 if check_status == 0 else check_status
    existing.write_bytes(sentinel)
    start = existing.stat()
    for label, args in (("check", ("--check",)), ("emit", ()),
                        ("named", ("--emit-c17-to", existing)),
                        ("absent", ("--emit-c17-to", absent))):
        p = run(raw, label, compiler, *args, source)
        status = check_status if label == "check" else emit_status
        assert p.returncode == status and not p.stdout, p
        if status:
            assert b"[" + diagnostic + b"]" in p.stderr, p
        else:
            assert not p.stderr, p
    end = existing.stat()
    assert (start.st_ino, start.st_mtime_ns, start.st_ctime_ns) == (
        end.st_ino, end.st_mtime_ns, end.st_ctime_ns)
    assert existing.read_bytes() == sentinel and not absent.exists()
    assert not list(raw.glob("*.tmp.*"))


def checked_names(output):
    functions, locals_ = {}, {}
    for line in output.decode().splitlines():
        kind, *fields = line.split()
        if kind == "function":
            name, id_ = fields
            functions[name] = id_
        if kind == "binding":
            function, name, id_ = fields
            locals_[function, name] = f"nl_local_{id_}"
    return functions, locals_


def insert_main(code, fn, observations):
    regex = rf"(static void nl_fn_{fn}\(void\)\n\{{\n)(.*?)(^\}}\n)"
    def instrument(match):
        main = match[2]
        for name, operation in observations:
            if name == "exit":
                anchor = r"(^    return;\n)"
                main, count = re.subn(anchor, lambda m: operation + "\n" + m[0],
                                      main, flags=re.M)
            else:
                anchor = rf"(^    const \w+ {name} = [^;\n]+;\n)"
                main, count = re.subn(anchor, lambda m: m[0] + operation + "\n",
                                      main, flags=re.M)
            assert count == 1, (name, main)
        return match[1] + main + match[3]
    changed, count = re.subn(regex, instrument, code, flags=re.M | re.S)
    assert count == 1
    return changed


def observe_serial(code, owned):
    functions, local = checked_names(owned)
    writes = re.findall(rb"^write plan (\d+) (\d+) (\d+) ", owned, re.M)
    assert writes == [(b"0", b"625", b"312")], owned
    assert re.search(rb"^value main \d+ live_divider 625 ", owned, re.M)
    observed = []
    for tag, binding, count in (("staged", "staged", 1), ("busy", "held", 1),
                                ("zero", "rejected", 1)):
        name = local["main", binding]
        observed.append((name,
            f'    if (divisions != {count} || changes != {count}) abort();\n'
            f'    printf("{tag} %u %zu %u %zu\\n", (unsigned){name}.f1, '
            f'{name}.f0.f0, (unsigned){name}.f0.f1, {name}.f2);'))
    original = local["main", "current"]
    observed.append(("exit", f'    printf("caller %zu %u\\n", {original}.f0, (unsigned){original}.f1);'))
    code = insert_main(code, functions["main"], observed)
    plan = local["stage_rate", "plan"]
    loan = re.findall(rf"size_t \*const (nl_local_\d+) = &{plan}\.f0;", code)
    assert len(loan) == 1
    store = rf"(^ +\*{loan[0]} = nl_incoming_(\d+);\n)"
    code, stores = re.subn(store, lambda m: f"        if ({loan[0]} != &{plan}.f0 || "
                            f"nl_replace_old_{m[2]} != 625 || nl_incoming_{m[2]} != 312) abort();\n"
                            "        ++changes;\n" + m[0], code, flags=re.M)
    quotient = r"(const size_t nl_binary_\d+ = )(nl_\w+) / (nl_local_\d+);"
    code, quotients = re.subn(quotient, r"\1measure_division(\2, \3);", code)
    assert stores == quotients == 1
    return """#include <stdio.h>
#include <stdlib.h>
static unsigned divisions, changes;
static size_t measure_division(size_t n, size_t d)
{
    if (n != 62400 || d != 200) abort();
    ++divisions;
    return n / d;
}
""" + code


def observe_scalar_results(code, owned, expected):
    functions, local = checked_names(owned)
    uses = []
    for name, value in expected.items():
        symbol = local["main", name]
        uses.append((symbol, f"    if ({symbol} != {value}) abort();"))
    return "#include <stdlib.h>\n" + insert_main(code, functions["main"], uses)


def native(raw, source, cc, sanitizer, label, program, output):
    src, exe = raw / (label + ".c"), raw / label
    src.write_bytes(program)
    options = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        options += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                    "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
    for opt in ("-O0", "-O2"):
        command = (cc, *options, opt, src, "-o", exe)
        assert not success(raw, label + opt + "-build", *command)
        assert success(raw, label + opt + "-native", exe) == output, (source, opt)
    exe.unlink()


def accept(raw, source, compiler, observer, receipt, cc, sanitizer):
    assert not success(raw, "check", compiler, "--check", source)
    original = success(raw, "emit", compiler, source)
    target = raw / "named.c"
    assert not success(raw, "named", compiler, "--emit-c17-to", target, source)
    assert target.read_bytes() == original and original
    owned = success(raw, "owned", observer, source)
    receipts = success(raw, "receipt", receipt, source)
    scalar = {"arm-quotient": {"nonzero": 312, "zero": 17},
              "field-literal": {"quotient": 312}}.get(source.stem)
    if scalar:
        assert receipts == f"ordinary quotient receipts {len(scalar)}\n".encode(), receipts
        observed, result = observe_scalar_results(original.decode(), owned, scalar), b""
    else:
        assert receipts == b"ordinary quotient receipts 3\n", receipts
        observed, result = observe_serial(original.decode(), owned), EXPECTED
    native(raw, source, cc, sanitizer, "pristine", original, b"")
    native(raw, source, cc, sanitizer, "observed", observed.encode(), result)


def main(compiler, observer, receipt, cc, sanitizer, *raw_path):
    for name, digest in FROZEN.items():
        assert sha256((HERE / name).read_bytes()).hexdigest() == digest
    assert EXPECTED in (HERE / "serial_rate_oracle.txt").read_bytes()
    named = (HERE / "serial_rate_named_clock.pank").read_text()
    assert named.count(GUARD) == 1
    inputs = {
        "mirrored-guard": named.replace(
            GUARD, "    if (usize(0) != rate) {\n        unit\n    } else {\n"
            "        return SerialStage { plan: plan, status: u8(2), ticket: ticket };\n    };\n"),
        "different-guard": named.replace(
            GUARD, "    let other = requested@clock;\n" + GUARD.replace("rate ==", "other ==")),
        "reachable-zero": named.replace(GUARD, ""),
        "zero-at-join": named.replace(
            GUARD, "    if (rate == usize(0)) { unit } else { unit };\n"),
        "zero-edge-continues": named.replace(
            GUARD, "    if (rate == usize(0)) {\n        unit\n    } else {\n"
            "        return SerialStage { plan: plan, status: u8(2), ticket: ticket };\n    };\n"),
        "all-actuals-nonzero": named.replace(GUARD, "").replace(
            "stage_rate(current, invalid, drained, usize(43))",
            "stage_rate(current, valid, drained, usize(43))"),
        "shadowed-divisor": named.replace(
            "        let divider = clock / rate;",
            "        let rate = usize(0);\n        let divider = clock / rate;"),
    }
    scope = nullcontext(raw_path[0]) if raw_path else TemporaryDirectory(prefix="p2234-")
    with scope as root:
        root = Path(root).resolve()
        root.mkdir(parents=True, exist_ok=True)
        cases = [HERE / name for name in
                 ("serial_rate_guard.pank", "serial_rate_named_clock.pank",
                  "arm-quotient.pank", "field-literal.pank")]
        for name, text in inputs.items():
            source = root / (name + ".pank")
            source.write_text(text)
            cases.append(source)
        positives = {"serial_rate_guard", "serial_rate_named_clock",
                     "arm-quotient", "field-literal", "mirrored-guard"}
        for source in cases:
            folder = root / source.stem
            folder.mkdir()
            if source.stem in positives:
                accept(folder, source, compiler, observer, receipt, cc, sanitizer)
            else:
                diagnostic = (b"USIZE-DIVISION-NONZERO" if source.stem == "all-actuals-nonzero"
                              else b"USIZE-DIVISION-ZERO")
                check_refusal(folder, compiler, source, diagnostic)
            print(source.stem, "PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
