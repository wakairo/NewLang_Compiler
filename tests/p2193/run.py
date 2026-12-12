"""Draft17.48 §18.1d. Exercise actual CHECK, owned, C17 and runtime."""
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

compiler, probe, cc, fixtures, sanitizer, *optimization = sys.argv[1:]
fixtures = Path(fixtures)
support = fixtures.parent / "integration"
observer = Path(__file__).with_name("observer.h").resolve()


@dataclass(frozen=True)
class Case:
    row: str
    name: str
    text: str
    policy: int = 0
    recipient: int = 0
    payloads: tuple[int, int] = (1, 2)


def fixture(name):
    return (fixtures / f"live_tail_{name}.nl").read_text()


def ending(text, local=False, returns=False):
    start = text.index("return LiveTail {")
    end = text.index("};", start) + 2
    construction = text[start + len("return "):end - 1]
    if local:
        return text[:start] + "let owned = " + construction + ";\n    " + (
            "return owned;" if returns else "owned") + text[end:]
    return text[:start] + ("return " + construction + ";" if returns else construction) + text[end:]


def add_relay(text, carrier, local, returns):
    if local:
        expression = "let transferred = operand; " + (
            "return transferred;" if returns else "transferred")
    else:
        expression = "return operand;" if returns else "operand"
    return text + f"\nfn forward_package(operand: {carrier}) -> {carrier} {{ {expression} }}\n"


def packet_suffix(text, hops, relay):
    stop = text.index("};", text.index("let packet = loan_read(")) + 2
    source, bindings = "packet", []
    for i in range(hops):
        target = f"receiver_{i}"
        actual = f"forward_package({source})" if relay else source
        bindings.append(f"let {target} = {actual};")
        source = target
    return text[:stop] + "\n" + "\n".join(bindings) + "\n" + re.sub(
        r"\bpacket\b", source, text[stop:])


def backing_prefix(text, site, hops):
    pattern = f"let OneBacking {{ allocation, raw }} = {site}_bundle;"
    assert text.count(pattern) == 1
    bindings, source = [], site + "_bundle"
    for i in range(hops):
        target = f"backing_{i}"
        bindings.append(f"let {target} = forward_package({source});")
        source = target
    bindings.append(f"let OneBacking {{ allocation, raw }} = {source};")
    return text.replace(pattern, "\n".join(bindings), 1)


base, custody, retained, fork = (
    fixture(name) for name in ("return", "custody", "packet_retained", "packet_fork"))
refused = custody.replace(
    "let admit_flag = Option<ptr<Node>>::None;",
    "let admit_flag = Option<ptr<Node>>::Some(ptr_h);")
some = lambda text: text.replace(
    "let policy=Option<ptr<Node>>::None;", "let policy=Option<ptr<Node>>::Some(ptr_h);")
cases = [
    Case("T01/T02/T03", "custody-accept", custody, 1, 1),
    Case("T04", "custody-refuse", refused, 2),
    Case("T05", "retained-none", retained, 1),
    Case("T05", "retained-some", some(retained), 2),
    Case("T06/T10", "direct-return-and-backing", base),
    Case("T06", "local-return", ending(base, local=True, returns=True)),
    Case("T12", "fork-none", fork, 1),
    Case("T12", "fork-some", some(fork), 2),
]

# A harmless first statement leaves the checked recovery edge and its
# complete Some payload intact. The receiver precedes the ordinary body walk.
recovery_arm = "Some(saved) => {\n"
assert custody.count(recovery_arm) == 1
cases.append(Case("T03", "recovery-leading-unit", custody.replace(
    recovery_arm, recovery_arm + "                            unit;\n"), 1, 1))

# The historical no-pre-read, parameter-rebinding and actual placed result
# witnesses exercise the same owners with different lexical carriers.
read_start = base.index("                    let seen = ")
read_end = base.index("                    let LiveTail {", read_start)
receive_end = base.index("} = loan_read", read_end) + len("} =")
placed = base[:read_end] + "                    let actual =" + base[receive_end:]
placed = placed.replace(
    "                    loan_read(owned_domain)",
    "                    let LiveTail { owned_ptr, owned_allocation, owned_domain } = actual;\n"
    "                    loan_read(owned_domain)", 1)
assert placed != base and "} = loan_read" not in placed
aliased = base.replace("    let old_link", "    let pp=p;let aa=a;let dd=d;\n    let old_link", 1)
aliased = aliased.replace("owned_ptr: p,", "owned_ptr: pp,").replace(
    "owned_allocation: a,", "owned_allocation: aa,").replace("owned_domain: d", "owned_domain: dd")
cases += [
    Case("T07", "no-pre-read", base[:read_start] + base[read_end:]),
    Case("T07", "formal-rebind", aliased),
    Case("T07", "placed-result", placed),
    Case("T07", "rename", base.replace("Node", "Cell").replace("payload", "data")
         .replace("detach_and_return_tail", "detach").replace("receive_and_release_tail", "end_tail")),
]
contexts = [
    ("custody", custody, 1, 1), ("refusal", refused, 2, 0),
    ("retained", some(retained), 2, 0), ("fork", fork, 1, 0),
]
for choice, (label, text, policy, recipient) in enumerate(contexts):
    local, returns = bool(choice & 2), bool(choice & 1)
    cases.append(Case("T09a", label + "-producer", ending(text, local, returns), policy, recipient))
    for hops in (1, 2):
        cases.append(Case("T08", f"{label}-lexical-{hops}",
                          packet_suffix(text, hops, relay=False), policy, recipient))
        relay = add_relay(packet_suffix(text, hops, relay=True), "LiveTail", local, returns)
        cases.append(Case("T09b", f"{label}-relay-{hops}", relay, policy, recipient))

for label, site, text, policy in [("head", "head", base, 0), ("tail", "tail", some(fork), 2)]:
    for hops in (1, 2):
        relay = add_relay(backing_prefix(text, site, hops), "OneBacking",
                          local=site == "tail", returns=hops == 2)
        cases.append(Case("T11", f"{label}-relay-{hops}", relay, policy))

for name, payloads in (("direct_no_local", (17, 149)),
                       ("read_without_match", (11, 67)),
                       ("pointer_alias", (17, 149))):
    profile = fixtures.parent / "p738" / f"profile_{name}.nl"
    cases.append(Case("T07", profile.stem, profile.read_text(), payloads=payloads))

terminal = "receive_and_release_tail(owned_ptr,owned_allocation,owned_domain)"
negatives = [
    ("T13", "wrong-allocation", retained.replace(terminal,
         terminal.replace("owned_allocation", "allocation_h")), 3),
    ("T14", "double-take", fork.replace(terminal, terminal + "; " + terminal), 3),
    ("T14", "omitted-terminal", retained.replace(terminal, "unit"), 3),
    ("T14", "reuse-carrier", add_relay(
         packet_suffix(retained, 1, relay=True).replace("=receiver_0;", "=packet;"),
         "LiveTail", True, True), 3),
    ("fence", "three-relays", add_relay(packet_suffix(retained, 2, relay=True).replace(
         "let receiver_1 = forward_package(receiver_0);", "let receiver_1 = forward_package(receiver_0);\n"
         "let extra = forward_package(receiver_1);").replace("=receiver_1;", "=extra;"),
         "LiveTail", False, True), 3),
    ("fence", "relay-extra-statement", add_relay(packet_suffix(retained, 1, relay=True),
         "LiveTail", False, False).replace("{ operand }", "{ unit; operand }"), 3),
    ("fence", "lexical-copy-between", packet_suffix(retained, 1, relay=False).replace(
         "let receiver_0 = packet;", "let independent = u8(73);\nlet receiver_0 = packet;", 1), 4),
    ("fence", "combined-site", add_relay(backing_prefix(packet_suffix(retained, 1, False),
         "head", 1), "OneBacking", False, False), 4),
]
assert all(text != retained and text != fork for _, _, text, _ in negatives)


def run(args, env=None):
    return subprocess.run(args, capture_output=True, env=env)


with tempfile.TemporaryDirectory(prefix="p2193-") as directory:
    root = Path(directory)
    for case in cases:
        source = root / (case.name + ".nl")
        source.write_text(case.text)
        checked = run([compiler, "--check", source])
        assert checked.returncode == 0 and not checked.stdout and not checked.stderr, (case, checked)
        owned = run([probe, source])
        cli = run([compiler, source])
        assert owned.returncode == cli.returncode == 0 and owned.stdout == cli.stdout and cli.stdout, (
            case, owned.stderr, cli.stderr)
        c, exe = root / "current.c", root / "native"
        c.write_bytes(cli.stdout)
        command = [cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                   optimization[0] if optimization else "-O2", "-DNDEBUG",
                   "-fno-builtin-malloc", "-fno-builtin-free",
                   f'-DNEWLANG_HEAP_OBSERVER="{observer}"',
                   f"-DP2193_POLICY={case.policy}", f"-DP2193_RECIPIENT={case.recipient}",
                   f"-DP2193_HEAD_PAYLOAD={case.payloads[0]}",
                   f"-DP2193_TAIL_PAYLOAD={case.payloads[1]}",
                   c, support / "two_heap_platform.c", "-Wl,--wrap=malloc", "-Wl,--wrap=free",
                   "-o", exe]
        if sanitizer != "none":
            command += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                        "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
        built = run(command)
        assert built.returncode == 0 and not built.stderr, (case.name, built.stderr.decode(errors='replace'))
        summary = []
        for trial in ["1", "2", None]:
            env = dict(os.environ)
            env.pop("NEWLANG_TEST_FAIL_CALL", None)
            if trial:
                env["NEWLANG_TEST_FAIL_CALL"] = trial
            native = run([exe], env)
            assert native.returncode == 0 and not native.stderr, (case.name, trial, native)
            summary.append(native.stdout.decode().strip())
        print(case.row, case.name, hashlib.sha256(source.read_bytes()).hexdigest(), *summary)

    for row, name, text, status in negatives:
        source = root / (name + ".nl")
        source.write_text(text)
        target = root / "preserved.c"
        for prior in [None, b"P2193 named output sentinel\n"]:
            if target.exists():
                target.unlink()
            if prior:
                target.write_bytes(prior)
            for flags in [[], ["--emit-c17-to", target]]:
                result = run([compiler, *flags, source])
                assert result.returncode == status and not result.stdout and result.stderr, (
                    row, name, result)
                assert target.read_bytes() == prior if prior else not target.exists()
        print(row, name, "C17", status, "stdout=0 and named unchanged")
