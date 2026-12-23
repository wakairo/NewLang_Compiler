#!/usr/bin/env python3
"""Stage1 source/check and current bounded Stage2B backend boundary.
Historical Stage1 inputs/oracles/results remain immutable.
"""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import tempfile

compiler, probe, owner_probe = sys.argv[1:]
r = Path(__file__).resolve().parent
expected = {
    'negative_duplicate_field': 'AVS-DECL-REGISTRATION',
    'negative_duplicate_fn': 'P11-DUPLICATE-FUNCTION',
    'negative_fn_collision': 'P11-DUPLICATE-FUNCTION',
    'negative_h_fn_collision': 'P11-DUPLICATE-FUNCTION',
    'negative_late_definition': 'P8-BODY-RESULT',
    'negative_read_only': 'P3-TYPE-MISMATCH',
    'negative_real_read_ref': 'P3-TYPE-MISMATCH',
    'negative_same_nominal': 'REC-DECL-DUPLICATE',
    'negative_unknown_type': 'P3-UNKNOWN-TYPE',
    'negative_wrong_copy': 'P3-TYPE-MISMATCH',
    'negative_wrong_field_type': 'P5-FIELD-TYPE',
    'negative_foreign_nominal': 'P5-DESTRUCTURE-TYPE',
    'negative_no_main': 'P3-UNKNOWN-CALLEE',
}
# Valid programs that only the shape of their declarations refused (#2429).
admitted = {'negative_reversed_h', 'negative_three_link', 'negative_two_h', 'negative_two_t', 'negative_wrong_self'}

def run(args):
    return subprocess.run(list(map(str,args)),capture_output=True)

cases=[]
for folder, manifest in [('sources','freeze.json'),('additional','additional-freeze.json')]:
    freeze=json.loads((r/manifest).read_text())
    for name,sha in freeze['sha256'].items():
        source=r/folder/name
        assert hashlib.sha256(source.read_bytes()).hexdigest()==sha
        cases.append(source)
original=json.loads((r/'history/p746-original-freeze.json').read_text())
for name in ['calibration_batch.nl','archive_window.nl']:
    source=r/'history'/name
    assert hashlib.sha256(source.read_bytes()).hexdigest()==original['sha256'][name]
    cases.append(source)
with tempfile.TemporaryDirectory(prefix='p752-cli-') as d:
    d=Path(d);target=d/'existing.c';fresh=d/'absent.c'
    for source in cases:
        negative=source.stem in expected
        assert negative or source.stem in admitted or not source.stem.startswith('negative_')
        # The sources, oracles and old Stage1 observations remain historical.
        mixed_native=not negative and source.name!='archive_window.nl'
        checked=run([compiler,'--check',source]); emitted=run([compiler,source])
        # A unit without main is a valid library for --check, as every other unit is.
        assert checked.returncode==(3 if negative and source.stem!='negative_no_main' else 0),(source,checked.stderr)
        assert emitted.returncode==(3 if negative else 0 if mixed_native else 4),emitted.stderr.decode()
        assert not checked.stdout and (bool(emitted.stdout) if mixed_native else not emitted.stdout)
        if negative:
            code=expected[source.stem]
            assert ('['+code+']').encode() in emitted.stderr,(source,emitted.stderr)
        elif mixed_native:
            assert not checked.stderr and not emitted.stderr
        else:
            assert not checked.stderr and b'V1-BACKEND-UNSUPPORTED' in emitted.stderr
        for destination in [target,fresh]:
            sentinel=b'previous correct C output\n'
            if destination==target:destination.write_bytes(sentinel)
            else:assert not destination.exists()
            named=run([compiler,'--emit-c17-to',destination,source])
            assert named.returncode==emitted.returncode and not named.stdout
            if mixed_native:
                assert destination.read_bytes()==emitted.stdout
                if destination==fresh:destination.unlink()
            else:
                assert destination.read_bytes()==sentinel if destination==target else not destination.exists()
            assert not list(d.glob(destination.name+'.*'))
        if not negative:
            if source.parent.name=='history':
                observed=run([owner_probe,source]);assert observed.returncode==0,observed.stderr.decode()
                assert b'PUBLIC producer=1 recipient=1 legacy_closed=1' in observed.stdout
                print(source.name,'historical owner-only receipts PASS; no joined proof')
            else:
                if source.stem in admitted:
                    continue
                observed=run([probe,'positive',source]);assert observed.returncode==0,observed.stderr.decode()
                print(source.name,observed.stdout.decode().strip())
        print(source.name,'CHECK',checked.returncode,'C17',emitted.returncode,'full C17 / named equality PASS' if mixed_native else 'zero C / named output preservation PASS')
print('Historical Stage1 freeze unchanged; mixed declarations have C17; native in P774 and P2429 tests')
