"""Run the frozen usize suites with the current call operand and literal rules."""

from pathlib import Path
import runpy
import sys


TESTS = Path(__file__).resolve().parents[1]
TRACE = runpy.run_path(str(TESTS / 'p2143' / 'scalar_native.py'))['positive']

ORDERED = ('chain', 'mixed_left', 'mixed_right', 'eq_minus', 'minus_eq', 'plus_minus', 'minus_plus')


def observe_call_operand(compiler, cc, sanitizer, folder, source, expected):
    flags = [] if sanitizer == 'none' else [
        '-fno-pie', '-no-pie', f'-fsanitize={sanitizer}', '-fno-sanitize-recover=all',
    ]
    callee, operand, value = expected
    TRACE(compiler, cc, flags, folder, source, ('main', callee),
          ['call main', f'call {callee}', f'return {callee} {operand}', f'local {value}'])


def main():
    family = sys.argv.pop(1)
    call_oracle = {'p589': ('f', 2, 5), 'p596': ('scalar', 7, 3)}[family]
    runner = TESTS / family / 'integration_test.py'
    code = runner.read_text()
    # An expression can hold more than one operator (#2560, tests/p2560).
    old = "            source = root/(name+'.nl')\n"
    assert code.count(old) == 1
    code = code.replace(old, "            if name in ordered:\n                continue\n" + old, 1)
    old = "            if oracle['candidate_cli']:"
    assert code.count(old) == 1
    code = code.replace(old, """            if name == 'call_operand':
                observe_call_operand(compiler, cc, sanitizer, folder, source, call_oracle)
                print(json.dumps(dict(source=name, check=0, c17=0, native_value=call_oracle[2],
                                      frozen_prediction=oracle['expected'])))
                continue
""" + old, 1)
    if family == 'p596':
        old = "                expected = oracle['expected']"
        assert code.count(old) == 1
        code = code.replace(old, old + "\n                if name == 'negative_literal':\n"
                            "                    expected = 'INTEGER-LITERAL-RANGE'", 1)
    else:
        # Ordinary integer reads reach the frozen ending-scope oracle.
        old = "                    expected = 'LOCAL-LOAN-PROFILE'"
        assert code.count(old) == 1
        code = code.replace(old, "                    expected = oracle['expected']", 1)
    sys.argv[0] = str(runner)
    exec(compile(code, str(runner), 'exec'),
         {'__file__': str(runner), '__name__': '__main__', 'ordered': ORDERED, 'call_oracle': call_oracle,
          'observe_call_operand': observe_call_operand})


if __name__ == '__main__':
    main()
