"""Owning sum results keep their cleanup paths across calls (#2596)."""

import json
import os
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory


CASES = Path(__file__).resolve().parent / "owner-result-cases"
TRACE = CASES.parent.parent / "p2507" / "trace.c"
WRAP = "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free"
BEFORE_ALLOCATION_FAILED = "N1:8x1"
TRIAL_ALLOCATION_FAILED = "A1:8x1 N2:1x1 F1"
RELEASE_SAME = "A1:8x1 A2:1x1 F2 F1"
RELEASE_NEW = "A1:8x1 A2:1x1 F1 F2"


def run(*command, env=None):
    return subprocess.run(command, env=env, capture_output=True, text=True,
                          timeout=30)


def succeed(*command, env=None):
    result = run(*command, env=env)
    assert result.returncode == 0 and not result.stderr, (command, result)
    return result.stdout


def assert_refusal(compiler, source, expected, output):
    output.write_text("previous output\n")
    for arguments in (("--check", source), ("--emit-c17-to", output, source)):
        result = run(compiler, *arguments)
        assert result.returncode == 3 and f"[{expected}]" in result.stderr, (
            arguments, result)
        assert not result.stdout and output.read_text() == "previous output\n"


def main_sources():
    transfer = (CASES / "transfer.nl").read_text()
    replaced = transfer.replace("release_heap(trial); Option<HeapArray<u8>>::Some(old)",
                                "release_heap(old); Option<HeapArray<u8>>::Some(trial)")
    reborrowed = replaced.replace("usize(3) < before", "usize(3) < len(s)")
    # Both source versions can be used by a caller that only needs to release.
    start = transfer.index("loan_read(returned)")
    end = transfer.index(";\n                    release_heap(returned)", start)
    observation = transfer[start:end]

    exchange = (CASES / "exchange.nl").read_text()
    exchange_start = exchange.index("fn use_pair(")
    exchange_end = exchange.index("fn main()", exchange_start)
    alias = "fn use_pair(p: ref<write,Store>) -> bool { two(p, p) }\n\n"
    live_alias = """fn use_pair(p: ref<write,Store>) -> bool {
    let span = array_span(p@data);
    let ok = two(p, p);
    if (usize(0) < len(span)) { store(element(span, usize(0)), u8(9)); }
    else { unit };
    ok
}

"""
    mixed = (CASES / "mixed.nl").read_text()
    normal = {
        "same-bound": (transfer, (RELEASE_SAME + " A3:3x1 F3",
                                  BEFORE_ALLOCATION_FAILED,
                                  TRIAL_ALLOCATION_FAILED,
                                  RELEASE_SAME + " N3:3x1")),
        "same-release": (transfer.replace(observation, "u8(1)"),
                         (RELEASE_SAME, BEFORE_ALLOCATION_FAILED, TRIAL_ALLOCATION_FAILED)),
        "new-release": (replaced.replace(observation, "u8(1)"),
                        (RELEASE_NEW, BEFORE_ALLOCATION_FAILED, TRIAL_ALLOCATION_FAILED)),
        "new-bound": (reborrowed, (RELEASE_NEW, BEFORE_ALLOCATION_FAILED,
                                   TRIAL_ALLOCATION_FAILED)),
        "exchange": (exchange, (RELEASE_NEW, BEFORE_ALLOCATION_FAILED,
                                 TRIAL_ALLOCATION_FAILED)),
        "same-place": (exchange[:exchange_start] + alias + exchange[exchange_end:],
                       ("A1:8x1 A2:1x1 F1 A3:2x1 F2 F3", BEFORE_ALLOCATION_FAILED,
                        "A1:8x1 N2:1x1 A3:2x1 F1 F3", "A1:8x1 A2:1x1 F1 N3:2x1 F2")),
        "mixed": (mixed, ("A1:4x1 F1 A2:4x1 F2 A3:3x1 F3",
                         "N1:4x1 A2:4x1 F2 A3:1x1 F3",
                         "A1:4x1 F1 N2:4x1 A3:1x1 F3",
                         "A1:4x1 F1 A2:4x1 F2 N3:3x1")),
    }
    delivery = (CASES / "delivery.nl").read_text()
    normal["delivery"] = (delivery, ("A1:3x1 F1 A2:3x1 F2",
                                     "N1:3x1 A2:3x1 F2",
                                     "A1:3x1 F1 N2:3x1"))
    refused = {
        "prior-return-bound": (replaced, "SPAN-ELEMENT-BOUNDS"),
        "prior-field-bound": (exchange.replace("usize(3) < len(after)", "usize(3) < before"),
                              "SPAN-ELEMENT-BOUNDS"),
        "live-alias": (exchange[:exchange_start] + live_alias + exchange[exchange_end:],
                       "HEAP-ARRAY-IN-USE"),
        "unreleased-bare": (mixed.replace("release_heap(array); usize(1)", "usize(1)"),
                            "P5-SCOPE-OBLIGATION"),
        "unreleased-boxed": (mixed.replace("release_heap(data); used", "used"),
                             "P5-SCOPE-OBLIGATION"),
        "unreleased-delivery": (delivery.replace("release_heap(array); u8(2)", "u8(2)"),
                                "P5-SCOPE-OBLIGATION"),
    }
    return normal, refused


def audit(compiler, sources):
    for source, names in ((sources / "same-release.nl", ("route", "forwarded")),
                          (sources / "exchange.nl", ("replace_owner", "forward")),
                          (sources / "mixed.nl", ("make",)),
                          (sources / "delivery.nl", ("relay", "finish"))):
        output = succeed(compiler, "--audit-summaries", source)
        records = [json.loads(line) for line in output.splitlines()]
        definitions = {record["function"]: record for record in records if "function" in record}
        for name in names:
            summary = definitions[name]
            assert summary["collected"] and summary["returns"] and summary["unused"] is None, summary
            if source.stem == "exchange":
                assert summary["premises"] == [{"live to write": "p"}], summary
                assert summary["effects"] == [{"kind": "Exchange", "parameter": "p",
                                               "place": "data"}], summary


def verify_native(host, flags, inputs, tests, work):
    native = work / "native"
    for opt in ("-O0", "-O2"):
        succeed(host, *flags, opt, *inputs, TRACE, WRAP, "-o", native)
        for fail, arguments, expected in tests:
            actual = succeed(native, *arguments, env=os.environ | {"P2507_FAIL": str(fail)})
            assert actual.split() == expected.split(), (arguments, fail, actual, expected)


def check_foreign(compiler, host, flags, work):
    source = CASES / "foreign.nl"
    succeed(compiler, "--check", source)
    library = work / "lib"
    succeed(compiler, "--emit-c-library", library, source, "--c-header", "foreign.h")
    tests = [(fail, (path,), expected) for path in ("direct", "forward")
             for fail, expected in enumerate(("C1 C2 C3 A1:3x1 F1 V3", "C1 C2 C3 N1:3x1 V0"))]
    verify_native(host, flags + ["-I", CASES, "-I", work],
                  [library.with_suffix(".c"), work / "lib_extern.c", CASES / "driver.c"],
                  tests, work)
    unsupported = work / "foreign-result.nl"
    unsupported.write_text("unchecked extern(c) fn make() -> Option<HeapArray<u8>>;\n"
                           "fn main() -> unit { unit }\n")
    assert_refusal(compiler, unsupported, "EXTERN-RESULT", work / "prior.c")


def main(compiler, host, sanitizer, *variants):
    flags = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    if "address" in sanitizer:
        flags += ["-fno-pie", "-no-pie"]
    normal, refused = main_sources()
    with TemporaryDirectory(prefix="p2596-owner-result-") as directory:
        work = Path(directory)
        generated = work / "program.c"
        for binary in (compiler, *variants):
            for name, (text, expected) in normal.items():
                source = work / (name + ".nl")
                source.write_text(text)
                succeed(binary, "--check", source)
                succeed(binary, "--emit-c17-to", generated, source)
                verify_native(host, flags, [generated],
                              [(fail, (), trace) for fail, trace in enumerate(expected)], work)
            for name, (text, diagnostic) in refused.items():
                source = work / (name + ".nl")
                source.write_text(text)
                assert_refusal(binary, source, diagnostic, generated)
            audit(binary, work)
            check_foreign(binary, host, flags, work)


if __name__ == "__main__":
    main(*sys.argv[1:])
