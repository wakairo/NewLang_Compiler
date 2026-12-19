"""Keep the frozen driver and observe the shared ordinary write in current C."""

import hashlib
from pathlib import Path
import re
import runpy
import sys


original = Path(__file__).with_name("run.py")
tests = original.resolve().parents[1]
record = runpy.run_path(str(tests / "support/c17_native_observation.py"))["observe_record_writes"]
native = runpy.run_path(str(tests / "p2177/run.py"))["native"]
observations = runpy.run_path(str(tests / "p2234/run.py"))
checked_names = observations["checked_names"]
insert_main = observations["insert_main"]

LATE_ORIGINAL = "82-late-original-control"


def late_original_observation(output, owned, phase, incoming):
    functions, locals_ = checked_names(owned)
    helper = functions["choose_MarkPair"]
    formal = locals_["choose_MarkPair", "quantity"]
    observed = record(output, (72, 203), ((0, incoming),)).decode()
    entry = rf"(^static uint8_t nl_fn_{helper}\(const size_t {formal}\)\n\{{\n)"
    observed, count = re.subn(
        entry,
        lambda match: match[1] + f"    if ({formal} != {phase}) abort();\n"
                                "    ++selector_calls;\n",
        observed,
        flags=re.M,
    )
    assert count == 1
    checks = (
        ("amount", phase),
        ("argument", phase),
        ("incoming", incoming),
        ("old", 72),
        ("updated", incoming),
        ("sibling", 203),
        ("old_again", 72),
    )
    guards = []
    values = []
    for name, expected in checks:
        variable = locals_["main", name]
        guards.append((variable, f"    if ({variable} != {expected}) abort();"))
        values.append(variable if name in ("amount", "argument") else f"(unsigned){variable}")
    trace = ('    printf("amount=%zu argument=%zu incoming=%u old=%u current=%u '
             'sibling=%u old_copy=%u calls=%u\\n", '
             + ", ".join(values) + ", selector_calls);")
    guards.append(("exit", "    if (selector_calls != 1) abort();\n" + trace))
    code = insert_main(observed, functions["main"], guards)
    trace_line = (f"amount={phase} argument={phase} incoming={incoming} old=72 "
                  f"current={incoming} sibling=203 old_copy=72 calls=1\n").encode()
    return ("#include <stdio.h>\nstatic unsigned selector_calls;\n" + code).encode(), trace_line


def run_native_pair(output, observed, hosts, sanitizer, folder, name, expected=b""):
    for index, host in enumerate(dict.fromkeys(hosts)):
        case = folder / f"{name}-{index}"
        case.mkdir()
        native(case, host, sanitizer, output, "plain")
        native(case, host, sanitizer, observed, "observed", expected)


def observe_write(output, historical, hosts, sanitizer, folder):
    print("C226 historical/current C SHA-256", hashlib.sha256(historical).hexdigest(),
          hashlib.sha256(output).hexdigest(), flush=True)
    observed = record(output, (72, 203), ((0, 119),))
    run_native_pair(output, observed, hosts, sanitizer, folder, "ordinary-write")


def main():
    frozen = original.read_bytes()
    assert hashlib.sha256(frozen).hexdigest() == (
        "95f6fba0ff60d6a78b8125cfa24ca5b2d005eb5bcf8a9214c91e74038c2d201f")
    text = frozen.decode()
    control = 'for name, expected in oracle["controls"].items():\n'
    old_bytes = '''    else:
        assert not result.stderr
        baseline = (p / "evidence" / (name + "-golden.c17")).read_bytes()
        assert result.stdout == baseline, "old control generated C changed"
'''
    current_checks = '''    else:
        assert not result.stderr
        if name == LATE_ORIGINAL:
            owned = run([checked_observer, "--names-only", source], name + "-owned-current")
            assert not owned.returncode and not owned.stderr, owned.stderr
            observed, trace = late_original_observation(result.stdout, owned.stdout, 13, 119)
            run_native_pair(result.stdout, observed, (gcc, clang), sanitizer, raw, name, trace)
            print(name, trace.decode().rstrip(), "strict O0/O2", flush=True)
        else:
            baseline = (p / "evidence" / (name + "-golden.c17")).read_bytes()
            if name == "81-literal-write-control":
                observe_write(result.stdout, baseline, (gcc, clang), sanitizer, raw)
            else:
                assert result.stdout == baseline, "old control generated C changed"
'''
    assert text.count(control) == text.count(old_bytes) == 1
    # The current positive consumes precisely the historical backend gap.
    # The frozen driver still checks the hashes, other controls and refusals.
    text = text.replace(control, control + '''    if name == LATE_ORIGINAL:
        assert (expected["check"], expected["emit"], expected["named"]) == (0, 4, 4)
        expected = dict(expected, emit=0, named=0)
''').replace(old_bytes, current_checks)
    checked_observer = sys.argv.pop()
    exec(compile(text, str(original) + ":current", "exec"),
         dict(globals(), __file__=str(original), checked_observer=checked_observer))


if __name__ == "__main__":
    main()
