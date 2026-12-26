"""Exercise ordinary integer values through CLI, owned metadata and native C."""
from contextlib import nullcontext
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / 'p2234' / 'run.py'))
run, success = SUPPORT['run'], SUPPORT['success']

HISTORICAL = {
    'fresh-numerator': 'p1596/source/fresh-numerator.nl',
    'local-remainder': 'p1572/source/dynamic-divisor.nl',
    'helper-remainder': 'p1579/source/named-divisor.nl',
    'helper-division': 'p1694/source/named-divisor.nl',
}

EXPECTED = {
    'integers': {
        'registered': 37, 'alternative': 61, 'fallback': 19, 'equality': 1,
        'inequality': 1, 'ordering': 1, 'small_signed': -126,
        'signed_divide': -3, 'signed_remainder': -2, 'min_remainder': 0,
        'unsigned_product': 65535, 'unsigned_difference': 1, 'next': 27,
        'modular_subtract': 65535, 'modular_product': 1,
        'modular_overflow': 2, 'modular_equal': 1,
    },
    'copy': {'share': 4, 'zero': 0, 'empty': 0, 'residual': 5,
             'no_residual': 0, 'compound': 3, 'compared': 1},
    'field': {'current': 18, 'sibling': 43, 'previous': 17},
    'fresh-numerator': {'value': 2},
    'local-remainder': {'result': 4},
    'helper-remainder': {'result': 5},
    'helper-division': {'count': 34, 'copy': 34},
    'quantity': {'named': 4, 'literal': 4, 'residual': 5, 'atom': 250,
                 'block': 250, 'total': 22, 'current': 7, 'sibling': 43},
    'copy-zero': {'result': 4, 'zero_edge': 17},
    'block-divisor': {'result': 5, 'zero_edge': 17},
    'combined-continuation': {'result': 4, 'zero_edge': 17},
    'result-arm': {'result': 4, 'residual': 5, 'error': 17},
    'result-arm-guard': {'result': 5, 'zero_edge': 17, 'error': 23},
    'gt-true-quotient': {'good': 4, 'zero_edge': 17},
    'lt-true-remainder': {'good': 5, 'zero_edge': 17},
    'le-false-quotient': {'good': 4, 'zero_edge': 17},
    'ge-false-remainder': {'good': 5, 'zero_edge': 17},
    'result-arm-positive': {'result': 5, 'zero_edge': 17, 'error': 23},
}


def exercise(raw, name, expected, compiler, observer, cc, sanitizer):
    raw.mkdir()
    source = HERE.parent / HISTORICAL[name] if name in HISTORICAL else HERE / (name + '.pank')
    assert not success(raw, 'check', compiler, '--check', source)
    emitted = success(raw, 'emit', compiler, source)
    named = raw / 'named.c'
    assert not success(raw, 'named', compiler, '--emit-c17-to', named, source)
    assert emitted and emitted == named.read_bytes()
    owned = success(raw, 'owned', observer, source)
    code = SUPPORT['observe_scalar_results'](emitted.decode(), owned, expected)
    native = SUPPORT['native']
    native(raw, source, cc, sanitizer, 'pristine', emitted, b'')
    native(raw, source, cc, sanitizer, 'observed', code.encode(), b'')
    print(name, 'CHECK, owned, strict C17 O0/O2 and native values', flush=True)


def refusal(raw, text, diagnostic, compiler):
    raw.mkdir()
    source = raw / 'control.pank'
    source.write_text(text)
    existing, absent = raw / 'existing.c', raw / 'absent.c'
    original = b'complete prior C output\x00\xff\n'
    existing.write_bytes(original)
    before = existing.stat()
    for label, flags in (('check', ('--check',)), ('emit', ()),
                         ('named', ('--emit-c17-to', existing)),
                         ('absent', ('--emit-c17-to', absent))):
        observed = run(raw, label, compiler, *flags, source)
        assert observed.returncode == 3 and not observed.stdout, observed
        assert ('[' + diagnostic + ']').encode() in observed.stderr, observed
    after = existing.stat()
    assert (before.st_ino, before.st_mtime_ns, before.st_ctime_ns) == (
        after.st_ino, after.st_mtime_ns, after.st_ctime_ns)
    assert existing.read_bytes() == original and not absent.exists()
    assert not list(raw.glob('*.tmp.*'))
    print(raw.name, diagnostic, 'stdout/named output preserved', flush=True)


def main(compiler, observer, host, sanitizer, *raw_path):
    scope = nullcontext(raw_path[0]) if raw_path else TemporaryDirectory(prefix='p2260-')
    with scope as output:
        root = Path(output).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, values in EXPECTED.items():
            exercise(root / name, name, values, compiler, observer, host, sanitizer)
        for name, spelling, diagnostic in (
            ('mismatched-width', 'u8(2) == u16(2)', 'INTEGER-OPERAND-TYPE'),
            ('mismatched-family', 'm8(2) == u8(2)', 'INTEGER-OPERAND-TYPE'),
            ('signed-literal-range', 'i8(-129)', 'INTEGER-LITERAL-RANGE'),
            ('modular-literal-range', 'm8(256)', 'INTEGER-LITERAL-RANGE'),
            ('unsigned-literal-range', 'u64(18446744073709551616)', 'INTEGER-LITERAL-RANGE'),
            ('unsigned-overflow', 'u8(255) + u8(1)', 'INTEGER-ARITHMETIC-RANGE'),
            ('signed-overflow', 'i8(-128) - i8(1)', 'INTEGER-ARITHMETIC-RANGE'),
            ('signed-min-overflow', 'i64(-9223372036854775808) / i64(-1)',
             'INTEGER-ARITHMETIC-RANGE'),
            ('modular-ordering', 'm32(7) < m32(8)', 'INTEGER-OPERATOR-TYPE'),
            ('modular-remainder', 'm8(7) % m8(3)', 'INTEGER-OPERATOR-TYPE'),
            ('zero-divisor', 'i8(2) / i8(0)', 'INTEGER-DIVISOR-ZERO'),
        ):
            refusal(root / name, 'fn main() -> unit { ' + spelling + '; unit }\n',
                    diagnostic, compiler)
        source = (HERE / 'copy.pank').read_text()
        different_value = source.replace('lanes == usize(0)', 'amount == usize(0)')
        refusal(root / 'different-value', different_value, 'USIZE-DIVISION-NONZERO', compiler)
        refusal(root / 'different-value-favorable-calls', different_value.replace(
            'quotient(usize(29), usize(0))', 'quotient(usize(29), usize(9))'),
            'USIZE-DIVISION-NONZERO', compiler)
        refusal(root / 'no-guard-after-join', source.replace(
            'if (lanes == usize(0)) {\n        usize(0)\n    } else {\n'
            '        if (amount == usize(0)) { usize(0) } else { pass(amount) / divisor }\n'
            '    }', 'if (lanes == usize(0)) { unit } else { unit }; pass(amount) / divisor'),
                'USIZE-DIVISION-NONZERO', compiler)
        refusal(root / 'unproved-overflow',
                'fn bad(x: u8, y: u8) -> u8 { x + y }\n'
                'fn main() -> unit { bad(u8(2), u8(3)); unit }\n',
                'INTEGER-ARITHMETIC-PRECISION', compiler)
        for name in ('different-value-after-copy', 'normal-join-after-copy', 'replaced-field'):
            refusal(root / name, (HERE / (name + '.pank')).read_text(),
                    'USIZE-DIVISION-NONZERO', compiler)
        for name in ('different-value-positive', 'false-edge-positive',
                     'join-after-positive', 'replaced-field-positive'):
            refusal(root / name, (HERE / (name + '.pank')).read_text(),
                    'USIZE-DIVISION-NONZERO', compiler)


if __name__ == '__main__':
    main(*sys.argv[1:])
