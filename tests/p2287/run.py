"""Exercise real CHECK evidence and native scalar values on both sides of a carry."""
from contextlib import nullcontext
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

from cases import cases
from repair import cases as repair_sources
from return_conversion import cases as return_conversions
from supplement import cases as supplemental_sources

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "p2271"))
from perturbations import SUPPORT, run_cases, success

sys.path.append(str(HERE.parent / "support"))
from parts import COUNT, INDEX  # noqa: E402

# The first run looks at these again, so it takes them.
TRACED = ("conversion-early-return", "conversion-normal-return", "loop-copy-subtract-multiply-divide",
          "conversion-calls-once", "three-carry-order")

SUPPLEMENT = {
    "widen-then-narrow": 43,
    "shadowed-numeric-type": "P10-RESERVED-NAME",
    "shadowed-named-widening": "P10-RESERVED-NAME",
    "shadowed-conversion": "P3-NOT-CALLABLE",
    "typed-carry-boundary": "P14-LOOP-PRECISION",
    "conversion-in-each-iteration": 65535,
    "conversion-on-unproved-exit": "NUMERIC-CONVERSION-PRECISION",
    "loop-field-version": "USIZE-DIVISION-ZERO",
    "signed-divisor-boundary": -4611686018427387904,
    "signed-min-over-minus-one": "INTEGER-ARITHMETIC-PRECISION",
    "conversion-calls-once": -17,
}

# These inputs request a nonzero carry at first use. The current checker
# rejects them, because a reachable Continue gives zero.
LOOP_CLOSURE_DIAGNOSTICS = {
    "loop-first-entry-only": "USIZE-DIVISION-NONZERO",
    "multi-entry-fact": "USIZE-DIVISION-NONZERO",
}

# Ordinary fixed-width and mixed-width headers now close. Keep the original
# expectations above and in repair.py with their source cases.
ORDINARY_INTEGER_HEADERS = {
    "typed-carry-boundary": 2,
    "multi-fixed-width-header-boundary": 0,
    # Without a Continue the body runs once, and the facts of the entry hold.
    "loop-weak-upper": 3,
}

def emit(raw, source, compiler):
    assert not success(raw, "check", compiler, "--check", source)
    generated = success(raw, "emit", compiler, source)
    path = raw / "named.c"
    assert not success(raw, "named", compiler, "--emit-c17-to", path, source)
    assert generated == path.read_bytes()
    return generated

def instrument(code, pattern, statement):
    def add(match):
        return match[0] + match["indent"] + statement(match) + "\n"
    code, count = re.subn(pattern, add, code, flags=re.M)
    assert count == 1, pattern
    return code

def loop_trace(code):
    return instrument(
        code,
        r"^(?P<indent> +)const size_t (?P<phase>nl_local_\d+) = nl_loop_carry_\d+;\n",
        lambda match: f'printf("phase %zu\\n", {match["phase"]});',
    )

def main(compiler, observer, legacy_observer, host, sanitizer, output=None):
    scope = nullcontext(output) if output else TemporaryDirectory(prefix="p2287-")
    with scope as directory:
        base = Path(directory).resolve()
        base.mkdir(parents=True, exist_ok=True)
        all_cases = list(cases())
        frozen = dict((name, text) for name, text, _ in all_cases)
        supplement = dict(supplemental_sources())
        repair = tuple(repair_sources())
        assert (HERE / "loop-carry.pank").read_text() == frozen["loop-copy-subtract-multiply-divide"]
        assert (HERE / "multi-carry.pank").read_text() == dict(
            (name, text) for name, text, _ in repair
        )["two-carry-two-edges"]
        current_cases = (
            *(case for case in all_cases if case[0] != "loop-add-control"),
            *((name, supplement[name], expected) for name, expected in SUPPLEMENT.items()),
            *repair, *return_conversions(),
        )
        traced = [case for case in current_cases if case[0] in TRACED]
        others = [case for case in current_cases if case[0] not in TRACED]
        assert len(traced) == len(TRACED)
        mine = [*(traced if INDEX == 0 else ()), *others[INDEX::COUNT]]
        run_cases(
            ((name, text, ORDINARY_INTEGER_HEADERS.get(
                name, LOOP_CLOSURE_DIAGNOSTICS.get(name, expected)))
             for name, text, expected in mine),
            {}, compiler, observer, host, sanitizer, base,
        )

        if INDEX:
            return

        for name, trace in (("conversion-early-return", b""),
                            ("conversion-normal-return", b"normal 65535\n")):
            raw = base / name
            code = instrument(
                (raw / "emit.stdout").read_text(),
                r"^(?P<indent> +)const size_t (?P<result>nl_binary_\d+) = [^;\n]+ \+ [^;\n]+;\n",
                lambda m: f'printf("normal %zu\\n", {m["result"]});',
            )
            SUPPORT["native"](raw, raw / "source.pank", host, sanitizer,
                              "normal-edge-trace", ("#include <stdio.h>\n" + code).encode(),
                              trace)

        raw = base / "loop-add-control"
        raw.mkdir()
        source = raw / "source.pank"
        source.write_text(frozen["loop-add-control"])
        receipt = success(raw, "owned", legacy_observer, source)
        assert b"root_custody=1" in receipt and b"private_current_status=0" in receipt
        code = emit(raw, source, compiler)
        SUPPORT["native"](raw, source, host, sanitizer, "pristine", code, b"")
        trace = (b'#include <stdio.h>\n#define NL_SCALAR_PHASE(v) printf("phase %zu\\n", (v))\n'
                 b'#define NL_SCALAR_RESULT(v) printf("exit %zu\\n", (v))\n')
        SUPPORT["native"](raw, source, host, sanitizer, "legacy-trace", trace + code,
                          b"phase 1\nphase 2\nphase 3\nphase 4\nexit 4\n")
        print("loop-add-control PASS", flush=True)

        raw = base / "loop-copy-subtract-multiply-divide"
        _, locals_ = SUPPORT["checked_names"]((raw / "owned.stdout").read_bytes())
        code = loop_trace((raw / "emit.stdout").read_text())
        for name in ("adjusted", "product", "quotient"):
            local = locals_["main", name]
            code = instrument(code, rf"^(?P<indent> +)const size_t {local} = nl_binary_\d+;\n",
                              lambda _, n=name, v=local: f'printf("{n} %zu\\n", {v});')
        SUPPORT["native"](raw, raw / "source.pank", host, sanitizer, "iteration-trace",
                          ("#include <stdio.h>\n" + code).encode(),
                          b"phase 8\nadjusted 6\nproduct 24\nquotient 3\n"
                          b"phase 6\nadjusted 4\nproduct 18\nquotient 4\n"
                          b"phase 4\nadjusted 2\nproduct 12\nquotient 6\n"
                          b"phase 2\nadjusted 0\nproduct 6\nquotient 12\nphase 0\n")

        raw = base / "loop-return-taken"
        raw.mkdir()
        source = raw / "source.pank"
        source.write_text(supplement["loop-return-taken"])
        success(raw, "owned", observer, "--names-only", source)
        generated = emit(raw, source, compiler)
        SUPPORT["native"](raw, source, host, sanitizer, "pristine", generated, b"")
        code = instrument(loop_trace(generated.decode()),
                          r"^(?P<indent> +)const size_t nl_local_\d+ = nl_loop_value_\d+;\n",
                          lambda _: 'puts("after loop");')
        SUPPORT["native"](raw, source, host, sanitizer, "early-return-trace",
                          ("#include <stdio.h>\n" + code).encode(), b"phase 5\n")
        print("loop-return-taken PASS", flush=True)

        raw = base / "conversion-calls-once"
        functions, _ = SUPPORT["checked_names"]((raw / "owned.stdout").read_bytes())
        code, count = re.subn(
            rf"(^static int8_t nl_fn_{functions['actual']}\([^;\n]+\)\n\{{\n)",
            r'\1    puts("actual");\n', (raw / "observed.c").read_text(), flags=re.M)
        assert count == 1
        SUPPORT["native"](raw, raw / "source.pank", host, sanitizer, "actual-trace",
                          ("#include <stdio.h>\n" + code).encode(), b"actual\n")

        raw = base / "three-carry-order"
        functions, _ = SUPPORT["checked_names"]((raw / "owned.stdout").read_bytes())
        code = (raw / "observed.c").read_text()
        signature = rf"^static size_t nl_fn_{functions['mark']}\(const size_t (nl_local_\d+)\)\n\{{\n"
        code, count = re.subn(signature, lambda match: match[0] +
                              f'    printf("actual %zu\\n", {match[1]});\n', code, flags=re.M)
        assert count == 1
        SUPPORT["native"](raw, raw / "source.pank", host, sanitizer, "carry-order",
                          ("#include <stdio.h>\n" + code).encode(),
                          b"actual 4\nactual 9\nactual 1\nactual 9\nactual 4\nactual 0\n")

if __name__ == "__main__":
    main(*sys.argv[1:])
