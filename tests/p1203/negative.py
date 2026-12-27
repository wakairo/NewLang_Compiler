"""Frozen source refusals preserve existing named-output bytes and identity."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
compiler = sys.argv[1]
for name, digest in json.loads((here / 'source-freeze-v1.json').read_text())['files'].items():
    assert hashlib.sha256((here / name).read_bytes()).hexdigest() == digest
with tempfile.TemporaryDirectory(prefix='p1203-negative-') as directory:
    target = Path(directory) / 'out.c'
    target.write_bytes(b'P1203 retained named output\n')
    before = (target.read_bytes(), target.stat().st_ino, target.stat().st_mtime_ns)
    for source in sorted((here / 'sources').glob('9*.nl')):
        # Ordinary loops accept two of them since #2437. tests/p2437 runs those.
        if 'sources/' + source.stem in json.loads((here.parent / 'p2437/admitted.json').read_text())['p1203']:
            continue
        # Nothing enters the arm of this one, so it is right since #2567. tests/p2567 runs it.
        if 'sources/' + source.stem in json.loads((here.parent / 'p2567/unentered.json').read_text())['p1203']:
            continue
        for command in [[compiler, '--check', source], [compiler, source],
                        [compiler, '--emit-c17-to', target, source]]:
            response = subprocess.run(list(map(str, command)), capture_output=True, timeout=30)
            assert response.returncode == 3 and not response.stdout
            assert b'precision' in response.stderr or b'error' in response.stderr
            assert (target.read_bytes(), target.stat().st_ino, target.stat().st_mtime_ns) == before
            assert list(Path(directory).iterdir()) == [target]
        print(source.stem, 'rejection/named-no-clobber PASS')
