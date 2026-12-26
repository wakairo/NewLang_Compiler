"""Check named forwarding of the two real bytes of one local record."""

import re
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


ASSIGN = re.compile(r'^    const uint8_t (nl_(?:local|call)_\d+) = ([^;]+);$', re.M)
CALL = re.compile(r'(nl_fn_\d+)\((nl_local_\d+)\)')
FUNCTION = re.compile(r'^static (?:void|uint8_t) (nl_fn_\d+)\(([^\n]*)\)\n\{\n(.*?)^}\n',
                      re.M | re.S)


def origin(expr, locals_):
    for _ in range(len(locals_) + 1):
        if expr not in locals_:
            return expr
        expr = locals_[expr]
    raise AssertionError('cyclic emitted Copy')


def helper(functions, name, forward):
    formals, body, _ = functions[name]
    formal = re.fullmatch(r'uint8_t (nl_local_\d+)', formals)[1]
    values = dict(ASSIGN.findall(body))
    ret = re.findall(r'^    return ([^;]+);$', body, re.M)
    assert len(ret) == 1 and '&' not in body
    result = origin(ret[0], values)
    if forward:
        leaf, argument = CALL.fullmatch(result).groups()
        assert leaf != name and len([e for e in values.values() if CALL.fullmatch(e)]) == 1
        assert origin(argument, values) == formal
        helper(functions, leaf, False)
    else:
        assert result == formal and not any(CALL.fullmatch(e) for e in values.values())


def instrument(code, shape, oracle):
    text = code.decode()
    functions = {m[1]: (m[2], m[3], m.start(3)) for m in FUNCTION.finditer(text)}
    entries = [run for run in functions.values() if run[0] == 'void']
    assert len(entries) == 1
    _, body, offset = entries[0]
    records = list(re.finditer(r'^    const nl_type_\d+ (nl_local_\d+) = \{ ([^}]+)\};$', body, re.M))
    assert len(records) == 1
    record = records[0]
    assert record[2] == ''.join(f'.f{index} = {value}, ' for index, value in oracle['initializer'])
    assignments = dict(ASSIGN.findall(body))
    calls = [match for expr in assignments.values() if (match := CALL.fullmatch(expr))]
    expected_fields = (oracle['field_index'],)
    if shape == 'both':
        expected_fields += (1 - expected_fields[0],)
    assert len(calls) == len(expected_fields)
    annotated, expected = [], []
    for call, index, value in zip(calls, expected_fields, (oracle['value'], oracle['sibling'])):
        source = f'{record[1]}.f{index}'
        assert origin(call[2], assignments) == source
        helper(functions, call[1], shape != 'direct')
        aliases = [name for name in assignments if name.startswith('nl_local_') and
                   origin(name, assignments) == call[0]]
        assert len(aliases) >= 2
        annotated.extend((call[2], aliases[-1]))
        expected.extend((value, value))
    sibling = f'{record[1]}.f{1 - expected_fields[0]}'
    siblings = [name for name, expr in assignments.items() if expr == sibling]
    assert siblings
    if shape == 'both':
        assert len(siblings) == 2
    else:
        assert len(siblings) == 1
        kept = [name for name, expr in assignments.items() if expr == calls[0][2]]
        assert len(kept) == 1
        annotated.append(kept[0])
        expected.append(oracle['value'])
    annotated.append(siblings[-1])
    expected.append(oracle['sibling'])
    ret = re.search(r'^    return;$', body, re.M)
    assert ret
    fmt = ','.join('%u' for _ in annotated)
    operands = ', '.join(f'(unsigned){part}' for part in annotated)
    line = f'    printf("{fmt}\\n", {operands});\n'
    position = offset + ret.start()
    return ('#include <stdio.h>\n' + text[:position] + line + text[position:]).encode(), (
        ','.join(map(str, expected)) + '\n').encode()


LEAF = '''fn keep_byte(value: u8) -> u8 {
    let copy = value;
    copy
}
'''
RELAY = '''fn report_byte(value: u8) -> u8 {
    let incoming = value;
    let routed = keep_byte(incoming);
    let report = routed;
    return report;
}
'''
SINGLE = '''fn main() -> unit {
    let frame = SampleFrame{fallback: u8(188), level: u8(53)};
    let selected = frame@level;
    let received = report_byte(selected);
    let result = received;
    let neighbor = frame@fallback;
    let kept = selected;
    return unit;
}
'''
BOTH = '''fn main() -> unit {
    let frame = SampleFrame{fallback: u8(188), level: u8(53)};
    let first = frame@level;
    let second = frame@fallback;
    let first_result = report_byte(first);
    let second_result = report_byte(second);
    let first_report = first_result;
    let second_report = second_result;
    let retained = frame@fallback;
    return unit;
}
'''
NORMAL = 'struct SampleFrame { level: u8, fallback: u8 }\n'
REVERSED = 'struct SampleFrame { fallback: u8, level: u8 }\n'


def invoke(*argv):
    return subprocess.run(argv, capture_output=True, timeout=60)


def preserved(path):
    st = path.stat()
    return st.st_ino, st.st_ctime_ns, st.st_mtime_ns, path.read_bytes()


def emit(compiler, folder, source, error=None, check_status=0):
    input_file, existing, absent = (folder / name for name in ('test.nl', 'existing.c', 'absent.c'))
    input_file.write_text(source)
    existing.write_bytes(b'/* original complete output */\n')
    old = preserved(existing)
    check = invoke(compiler, '--check', input_file)
    assert check.returncode == check_status and not check.stdout, check
    ordinary = invoke(compiler, input_file)
    status = check_status or (4 if error else 0)
    assert ordinary.returncode == status, ordinary
    for destination in (existing, absent):
        named = invoke(compiler, '--emit-c17-to', destination, input_file)
        assert named.returncode == status and not named.stdout, named
        if error:
            assert error in named.stderr and preserved(existing) == old and not absent.exists()
        else:
            assert not named.stderr and destination.read_bytes() == ordinary.stdout
    if error:
        assert not ordinary.stdout and error in ordinary.stderr
        assert set(folder.iterdir()) == {input_file, existing}
    else:
        assert ordinary.stdout and not ordinary.stderr and not check.stderr
        assert set(folder.iterdir()) == {input_file, existing, absent}
    return ordinary.stdout


def native(folder, cc, sanitizer, source, expected):
    code, program = (folder / name for name in ('native.c', 'native'))
    code.write_bytes(source)
    flags = ['-std=c17', '-pedantic-errors', '-Wall', '-Wextra', '-Werror', '-O2']
    if sanitizer != 'none':
        flags += [f'-fsanitize={sanitizer}', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        if sanitizer == 'address':
            flags += ['-fno-pie', '-no-pie']
    build = invoke(cc, *flags, code, '-o', program)
    assert build.returncode == 0 and not (build.stdout or build.stderr), build
    run = invoke(program)
    assert run.returncode == 0 and run.stdout == expected and not run.stderr, run


def main(compiler, cc, sanitizer):
    normal = NORMAL + LEAF + RELAY + SINGLE
    both = REVERSED + LEAF + RELAY + BOTH
    cases = ((normal.replace('    return report;', '    report'), 'forward', 0),
             (both, 'both', 1),
             (normal.replace('    let routed = keep_byte(incoming);\n'
                             '    let report = routed;\n    return report;',
                             '    keep_byte(incoming)'), 'forward', 0))
    with TemporaryDirectory() as temp:
        root = Path(temp)
        for number, (source, shape, index) in enumerate(cases):
            case = root / f'accept-{number}'
            case.mkdir()
            code = emit(compiler, case, source)
            oracle = dict(field_index=index, value=53, sibling=188,
                          initializer=((1 - index, 188), (index, 53)))
            observed, expected = instrument(code, shape, oracle)
            native(case, cc, sanitizer, code, b'')
            native(case, cc, sanitizer, observed, expected)
        others = (
            (normal.replace('keep_byte(incoming)', 'keep_byte(u8(53))'), 0, None),
            (normal.replace('report_byte(selected)', 'report_byte(u8(53))'), 0, None),
            (normal.replace('return report;', 'return incoming;'), 0, None),
            (normal.replace('return report;', 'let another = keep_byte(report);\n    return another;'),
             0, None),
            (normal.replace('keep_byte(incoming)', 'unregistered(incoming)'), 3, b'P3-UNKNOWN-CALLEE'),
        )
        for number, (source, status, error) in enumerate(others):
            case = root / f'other-{number}'
            case.mkdir()
            code = emit(compiler, case, source, error, status)
            if not error:
                native(case, cc, sanitizer, code, b'')


if __name__ == '__main__':
    main(*sys.argv[1:])
