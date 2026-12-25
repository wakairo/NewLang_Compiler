"""Measure the selected §18.1e owner paths through CHECK, C17 and native."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


compiler, probe, cc, sanitizer, *flags = sys.argv[1:]
HERE = Path(__file__).resolve().parent
FIXTURES = HERE / "fixtures"
SUPPORT = HERE.parent / "integration" / "two_heap_platform.c"


def run(command, env=None):
    return subprocess.run(command, env=env, capture_output=True)


def success(command, env=None):
    result = run(command, env)
    assert result.returncode == 0 and not result.stderr, (command, result)
    return result.stdout


def strict_command(source, executable):
    command = [
        cc, "-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror",
        flags[0] if flags else "-O2", "-DNDEBUG",
        "-fno-builtin-malloc", "-fno-builtin-free",
        source, SUPPORT, "-Wl,--wrap=malloc", "-Wl,--wrap=free", "-o", executable,
    ]
    if sanitizer != "none":
        command += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                    "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
    return command


def native(source, output, exe, typed, selected, continuation=None, control=False):
    assert not success([compiler, "--check", source])
    emitted = success([compiler, source])
    assert emitted and success([probe, source]) == emitted
    assert not success([compiler, "--emit-c17-to", output, source])
    assert emitted == output.read_bytes()
    observer = (HERE.parent / "p2193" if control else HERE) / "observer.h"
    command = strict_command(output, exe) + [f'-DNEWLANG_HEAP_OBSERVER="{observer}"']
    if control:
        command += ["-DP2193_POLICY=0", "-DP2193_RECIPIENT=0",
                    "-DP2193_HEAD_PAYLOAD=1", "-DP2193_TAIL_PAYLOAD=2"]
    else:
        command += [
            f'-DNEWLANG_NODE_OBSERVER="{observer}"',
            f"-DP2199_TYPED={int(typed)}",
            f"-DP2199_SELECTED={selected}",
            f"-DP2199_TRACK_CONTINUATION={int(continuation is not None)}",
            f"-DP2199_EXPECT_CONTINUATION={int(bool(continuation))}",
        ]
    assert not success(command)
    results = []
    for failure in ("1", "2", ""):
        env = dict(os.environ)
        if failure:
            env["NEWLANG_TEST_FAIL_CALL"] = failure
        else:
            env.pop("NEWLANG_TEST_FAIL_CALL", None)
        summary = success([exe], env).decode().strip()
        if not control:
            expected = {
                "1": "trials=1 cleanup=0,0 payload=0 normal=0",
                "2": "trials=2 cleanup=1,0 payload=0 normal=0",
                "": f"trials=2 cleanup={2 - selected},{1 + selected} "
                    f"payload={43 if typed else 0} normal={int(bool(continuation))}",
            }
            assert summary == expected[failure], (source, failure, summary)
        results.append(summary)
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    print(source.stem, digest, *results)


def rejected(source, output, message):
    assert message in run([compiler, "--check", source]).stderr
    for prior in (None, b"preserved P2199 destination\n"):
        output.unlink(missing_ok=True)
        if prior:
            output.write_bytes(prior)
        for options in ([], ["--emit-c17-to", output]):
            result = run([compiler, *options, source])
            assert result.returncode == 3 and not result.stdout and message in result.stderr
            assert (output.read_bytes() if output.exists() else None) == prior
    print(source.stem, message.decode(), "stdout=0 named unchanged")


def live_tail_entry_rebindings(text, source, root, output, exe, selected):
    start = text.index("                    let selected = if (keep_first)")
    end = text.index("                    let LiveTail{")
    prefix, choice, suffix = text[:start], text[start:end], text[end:]
    assert len(re.findall(r"\bpacket\b", choice)) == 2
    forward = "                    let forwarded = packet;\n"
    entry = root / f"{source.stem}-entry-rebind.nl"
    entry.write_text(prefix + forward + re.sub(r"\bpacket\b", "forwarded", choice) + suffix)
    native(entry, output, exe, True, selected, control=True)
    through = root / f"{source.stem}-entry-exit-rebinds.nl"
    through.write_text(
        prefix + forward
        + "                    let entry_copy = u8(73);\n"
        "                    let second_receiver = forwarded;\n"
        "                    let third_receiver = second_receiver;\n"
        + re.sub(r"\bpacket\b", "third_receiver", choice)
        + "                    let exit_copy = u8(91);\n"
        "                    let final_receiver = selected;\n"
        + suffix.replace("=selected;", "=final_receiver;", 1)
    )
    native(through, output, exe, True, selected, control=True)
    if selected == 0:
        reused = root / "LT-NEG-reuse-before-if.nl"
        reused.write_text(entry.read_text().replace(
            forward, forward + "                    let duplicate = packet;\n", 1
        ))
        rejected(reused, output, b"P3-USE-AFTER-CONSUME")


with tempfile.TemporaryDirectory(prefix="p2199-") as directory:
    root = Path(directory)
    output, exe = root / "current.c", root / "native"
    for row in ("N2-raw", "N2-typed", "R1-then", "R1-else", "R0", "LT-same"):
        for selected, condition in enumerate(("true", "false")):
            source = FIXTURES / f"{row}-{condition}.nl"
            native(source, output, exe, row != "N2-raw", selected,
                   control=row == "LT-same")
            if row == "LT-same":
                text = source.read_text()
                live_tail_entry_rebindings(text, source, root, output, exe, selected)
                destructure = "                    let LiveTail{owned_ptr,owned_allocation,owned_domain}=selected;"
                assert text.count(destructure) == 1
                move = "                    let forwarded = selected;\n"
                one = root / f"{source.stem}-one-rebind.nl"
                one.write_text(text.replace(
                    destructure, move + destructure.replace("=selected;", "=forwarded;")
                ))
                native(one, output, exe, True, selected, control=True)
                interleaved = root / f"{source.stem}-interleaved-rebinds.nl"
                interleaved.write_text(text.replace(
                    destructure,
                    "                    let independent = u8(73);\n" + move +
                    "                    let another = forwarded;\n"
                    "                    let result = another;\n" +
                    destructure.replace("=selected;", "=result;")
                ))
                native(interleaved, output, exe, True, selected, control=True)
                if condition == "true":
                    reused = root / "LT-NEG-reuse-after-forward.nl"
                    reused.write_text(one.read_text().replace(
                        move, move + "                    let duplicate = selected;\n"
                    ))
                    rejected(reused, output, b"P3-USE-AFTER-CONSUME")
            if row.startswith("R1"):
                marker = "    let selected_again = chosen;"
                text = source.read_text()
                assert text.count(marker) == 1
                observed = root / f"{source.stem}-observe-continuation.nl"
                observed.write_text(text.replace(marker, "    let observed = u8(73);\n" + marker))
                native(observed, output, exe, True, selected,
                       continuation=(selected != (0 if row == "R1-then" else 1)))
    native(FIXTURES / "SHAPE-rebind.nl", output, exe, False, 0)
    for selected, condition in enumerate(("true", "false")):
        original = FIXTURES / f"N2-typed-{condition}.nl"
        text = original.read_text()
        signature = "keep_first: bool, first: OneBacking, second: OneBacking"
        arguments = "choose_packet(keep_first, first, second)"
        assert text.count(signature) == text.count(arguments) == 1
        reordered = root / f"N2-typed-{condition}-reordered-actuals.nl"
        reordered.write_text(text.replace(
            signature, "second: OneBacking, keep_first: bool, first: OneBacking"
        ).replace(arguments, "choose_packet(second, keep_first, first)"))
        native(reordered, output, exe, True, selected)
    for name, message in (
        ("NEG-JOIN", b"P6-AVAILABILITY-JOIN"),
        ("NEG-NORMAL-DROP", b"P5-SCOPE-OBLIGATION"),
        ("NEG-EXIT", b"P5-SCOPE-OBLIGATION"),
        ("NEG-RETURN-LOAN", b"P9-RETURN-CONTEXT"),
        ("NEG-RAW", b"P5-DUPLICATE-BINDING"),
        ("NEG-RAW-inner-scope", b"P4-ALLOCATION-MISMATCH"),
        ("NEG-REUSE", b"P3-USE-AFTER-CONSUME"),
        ("NEG-REUSE-in-arm", b"P3-USE-AFTER-CONSUME"),
        ("LT-NEG-REUSE-past-join", b"P3-USE-AFTER-CONSUME"),
    ):
        rejected(FIXTURES / f"{name}.nl", output, message)
