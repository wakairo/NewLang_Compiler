"""Current P1217 CLI gate with exact-memory scalar loop observations."""
from pathlib import Path
import hashlib
import json
import runpy
import subprocess
import sys

compiler, output, cc, sanitizer = sys.argv[1:]
here = Path(__file__).resolve().parent
out = Path(output)
out.mkdir()
manifest = json.loads((here / 'source-freeze-v1.json').read_bytes())
for name, expected in manifest['files'].items():
    assert hashlib.sha256((here / name).read_bytes()).hexdigest() == expected, name
for name, expected in json.loads((here / 'source-freeze-v3.json').read_bytes())['files'].items():
    assert hashlib.sha256((here / name).read_bytes()).hexdigest() == expected, name
oracle = json.loads((here / 'oracle-v3.json').read_bytes())
native = runpy.run_path(str(here.parent / 'p2177/run.py'))
accepted_now = {'06-no-write-control.nl', '07-no-write-scalar-control.nl'}
summary = []
for name in sorted(oracle['positive']) + sorted(oracle['negative']) + sorted(oracle['unsupported']):
    positive = name in oracle['positive'] or name in accepted_now
    source = here / 'sources' / name
    stem = source.stem
    checked = subprocess.run([compiler, '--check', str(source)], capture_output=True)
    (out / (stem + '.check.stdout')).write_bytes(checked.stdout)
    (out / (stem + '.check.stderr')).write_bytes(checked.stderr)
    target = out / (stem + '.c')
    target.write_bytes(b'P1217 original named C17 output\n')
    before = (target.read_bytes(), target.stat().st_ino, target.stat().st_mtime_ns)
    emitted = subprocess.run([compiler, '--emit-c17-to', str(target), str(source)], capture_output=True)
    (out / (stem + '.emit.stdout')).write_bytes(emitted.stdout)
    (out / (stem + '.emit.stderr')).write_bytes(emitted.stderr)
    after = (target.read_bytes(), target.stat().st_ino, target.stat().st_mtime_ns)
    row = dict(source=name, positive=positive, check=checked.returncode, emit=emitted.returncode,
               check_diagnostic=checked.stderr.decode(), emit_diagnostic=emitted.stderr.decode(),
               no_clobber=after == before if emitted.returncode else None,
               generated_sha256=hashlib.sha256(target.read_bytes()).hexdigest() if not emitted.returncode else None)
    summary.append(row)
    (out / 'FIRST-summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(name, 'CHECK', checked.returncode, 'C17', emitted.returncode, flush=True)
    if name in accepted_now:
        assert checked.returncode == emitted.returncode == 0, row
        code = target.read_bytes()
        ordinary = native['instrument'](code, source.read_text(), 0, 0, {
            'original.f0': 38, 'original.f1': 227, 'count': 3,
            'after': 38, 'sibling': 227, 'result': 3,
        })
        stdout = subprocess.run([compiler, str(source)], capture_output=True, timeout=15)
        assert stdout.returncode == 0 and stdout.stdout == code and not stdout.stderr
        assert not checked.stdout and not checked.stderr and not emitted.stdout and not emitted.stderr
        native['native'](out, cc, sanitizer, code, stem + '-plain')
        native['native'](out, cc, sanitizer, ordinary, stem + '-observed')
        print(name, 'strict/native result=3 fields=38/227 stores=0', flush=True)
    elif positive:
        assert checked.returncode == emitted.returncode == 0, row
        strict = subprocess.run([cc, '-std=c17', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-fsyntax-only', str(target)], capture_output=True)
        (out / (stem + '.syntax.stdout')).write_bytes(strict.stdout)
        (out / (stem + '.syntax.stderr')).write_bytes(strict.stderr)
        assert strict.returncode == 0, strict.stderr.decode()
    else:
        if name in oracle['unsupported']:
            assert checked.returncode == oracle['unsupported'][name]['expected_check']
            assert oracle['unsupported'][name]['diagnostic'] in checked.stderr.decode()
        assert checked.returncode != 0 and emitted.returncode != 0 and before == after, row
print('P1217 source CHECK / C17 strict syntax / refusal no-clobber PASS')
