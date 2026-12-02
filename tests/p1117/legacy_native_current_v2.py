"""Replay the hashed legacy sources with the current comparison oracles."""
from pathlib import Path
import hashlib
import json
import re
import sys

# The p603 fixture digest is still checked against its frozen manifest.
P603_ORDERING = {
    'le.nl': ('<=', (2, 3), 1),
    'gt.nl': ('>', (2, 3), 0),
}


def observe_p603_ordering(code, operator, operands, truth):
    stages = list(re.finditer(
        r'^    const size_t (nl_cmp_(left|right)_(\d+)) = '
        r'\(\(size_t\)UINTMAX_C\((\d+)\)\);$', code, re.M))
    assert len(stages) == 2, 'expected two original quantity operand stages'
    left, right = stages
    assert (left[2], right[2]) == ('left', 'right') and left[3] == right[3], stages
    assert (int(left[4]), int(right[4])) == operands, 'wrong staged operand values'
    results = list(re.finditer(r'^    const _Bool (nl_local_\d+) = ([^;]+);$', code, re.M))
    assert len(results) == 1, 'expected one original typed Bool result'
    result = results[0]
    assert left.end() < right.start() and right.end() < result.start(), 'source order'
    assert result[2] == f'({left[1]} {operator} {right[1]})', 'wrong comparison expression'
    observation = (f'\n    if ({left[1]} != ((size_t)UINTMAX_C({operands[0]})) || '
                   f'{right[1]} != ((size_t)UINTMAX_C({operands[1]})) || '
                   f'{result[1]} != {truth}) exit(91);')
    return '#include <stdlib.h>\n' + code[:result.end()] + observation + code[result.end():]


data = Path(__file__).resolve().parent
root = data.parents[1]
family = sys.argv.pop(1)
oracle = json.loads((data / 'legacy-native-oracle-v9.json').read_bytes())
source = root / oracle['source']
assert hashlib.sha256(source.read_bytes()).hexdigest() == oracle['source_sha256']
assert source.read_text() == oracle['source_text']
path = root / oracle['scripts'][family]['path']
raw = path.read_bytes()
assert hashlib.sha256(raw).hexdigest() == oracle['scripts'][family]['sha256']
text = raw.decode()
if family == 'p603':
    before = "            old = baseline['cases'][path][mode]"
    after = before + '''
            if path == 'tests/p504/unknown.nl':
                old = current_oracle[mode]
                if mode == 'check':
                    require(not result.stderr, 'current unknown CHECK diagnostic')'''
else:
    assert family == 'p504'
    before = '''            else:
                status, category, code = failures[name]'''
    after = '''            elif name == 'unknown.nl':
                for mode, result in (('check', checked), ('c17', emitted)):
                    expected = current_oracle[mode]
                    require(result.returncode == expected['exit'] and
                            hashlib.sha256(result.stdout.encode()).hexdigest() == expected['sha256'],
                            f'current unknown boundary: {result}')
                    require(expected['diagnostic'] in result.stderr if expected['exit'] else
                            not result.stderr, 'current unknown diagnostic')
                print(json.dumps(dict(source=name, check=0, c17=4, c_bytes=0,
                                      oracle='P1117 prospective v9; old oracle retained')))
''' + before
assert text.count(before) == 1
text = text.replace(before, after, 1)
if family == 'p603':
    extension = json.loads((data / 'legacy-native-oracle-v10.json').read_bytes())
    entry = root / extension['source']
    assert hashlib.sha256(entry.read_bytes()).hexdigest() == extension['source_sha256']
    assert entry.read_text() == extension['source_text']
    before = "            else:\n                for result in (check, emitted):"
    after = """            elif name == 'unknown.nl':
                require(check.returncode == emitted.returncode == 0 and not check.stdout and
                        not check.stderr and not emitted.stderr and emitted.stdout,
                        'prospective unused unknown predicate definition boundary')
                execute(Path(temp), cc, 'current-unknown-less', emitted.stdout, 0, sanitizer)
                print(json.dumps(dict(source=name, check=0, c17=0, native=0,
                                      oracle='P1117 prospective v10; original precision oracle retained')))
            elif name in current_ordering:
                operator, operands, truth = current_ordering[name]
                require(check.returncode == emitted.returncode == 0 and not check.stdout and
                        not check.stderr and not emitted.stderr and emitted.stdout,
                        f'current ordering admission {name}: {check} {emitted}')
                observed = observe_ordering(emitted.stdout, operator, operands, truth)
                statuses = {
                    'plain': execute(Path(temp), cc, name+'current-plain', emitted.stdout, 0, sanitizer),
                    'observed': execute(Path(temp), cc, name+'current-observed', observed, 0, sanitizer),
                }
                print(json.dumps(dict(source=name, sha256=digest, check=0, c17=0,
                                      operator=operator, operands=operands, truth=truth,
                                      native=statuses, sanitizer=sanitizer)))
""" + before
    assert text.count(before) == 1
    text = text.replace(before, after, 1)
sys.argv[0] = str(path)
exec(compile(text, str(path) + ':C212-prospective-v9', 'exec'),
     {'__file__': str(path), '__name__': '__main__', 'current_oracle': oracle['current'],
      'current_ordering': P603_ORDERING, 'observe_ordering': observe_p603_ordering})
