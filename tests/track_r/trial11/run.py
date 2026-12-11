#!/usr/bin/env python3
"""Replay the immutable Trial 11 R sources and collect first-run evidence."""
import argparse
from collections import Counter
from hashlib import sha256
import itertools
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
MANIFEST = ROOT / 'manifest.json'
OWNED = ROOT / 'owned_oracle.json'
WORLDS = {'first-none': 1, 'second-none': 2, 'both-some': 0}
ROWS = {f'T{id:02}' for id in range(1, 16)} - {'T09'} | {'T09a', 'T09b'}
STRICT = ('-std=c17', '-pedantic-errors', '-Wall', '-Wextra', '-Werror')
WRAP = ('-Wl,--wrap=malloc,--wrap=calloc,--wrap=free',)
SENTINEL = b'/* pre-existing Trial 11 output */\n'
OOM_INJECTED = b'R11 compiler ENOMEM injected\n'
OOM_COUNT = re.compile(rb'^R11 compiler allocation count (\d+)$', re.M)
REPORT = []


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def save_json(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True) + '\n')


def verify():
    inventory = json.loads(MANIFEST.read_text())
    assert inventory['schema'] == 1
    cases = inventory['cases']
    ids = {case['id'] for case in cases}
    assert len(ids) == len(cases)
    expect = {ROOT / case['source'] for case in cases}
    assert expect == set((ROOT / 'cases').glob('*.nl'))
    for case in cases:
        assert sha(ROOT / case['source']) == case['sha256'], case['id']
        if case['kind'] == 'native':
            assert set(case['worlds']) == set(WORLDS), case['id']
        else:
            assert case['control'] in ids and case['rejection'], case['id']
    assert ROWS == {row for case in cases for row in case['rows']}
    pair_cases = [case for case in cases if case['id'].startswith('pairs-')]
    axes = ['transport', 'context', 'world', 'ending', 'names', 'order']
    matrix = [dict(case, world=world) for case in pair_cases for world in case['worlds']]
    for left, right in itertools.combinations(axes, 2):
        observed = {(case[left], case[right]) for case in matrix}
        expected = set(itertools.product({case[left] for case in matrix},
                                         {case[right] for case in matrix}))
        assert observed == expected, (left, right, expected - observed)
    assert len(pair_cases) == 16
    assert {case['hops'] for case in cases if 'T08' in case['rows']} == {1, 2}
    for context in {'accept', 'refuse', 'retained', 'fork'}:
        assert {case['hops'] for case in cases if 'T08' in case['rows']
                and case['context'] == context} == {1, 2}
    for row in ('T09b', 'T11'):
        subset = [case for case in cases if row in case['rows']]
        assert {case['hops'] for case in subset} == {1, 2}
        assert {case['form'] for case in subset} == {
            'direct-tail', 'direct-return', 'local-tail', 'local-return'}
        if row == 'T11':
            assert {(case['site'], case['hops']) for case in subset} == set(
                itertools.product(('head', 'tail'), (1, 2)))
    for row in ('T05', 'T12'):
        assert {case['policy'] for case in cases if row in case['rows']} == {
            'none', 'some-head'}
    mutations = json.loads(OWNED.read_text())['mutations']
    assert all(m['control'] in ids for m in mutations)
    assert {m['row'] for m in mutations} == {'T13', 'T15'}
    assert len({m['id'] for m in mutations}) == len(mutations)
    return cases


def result(case, stage, status, detail=None):
    REPORT.append(dict(case=case, stage=stage, status=status, detail=detail))


def invoke(directory, label, command, environment=None):
    command = [str(value) for value in command]
    save_json(directory / f'{label}.command.json', command)
    try:
        run = subprocess.run(command, capture_output=True, env=environment, timeout=60)
    except (OSError, subprocess.TimeoutExpired) as error:
        (directory / f'{label}.error').write_text(str(error) + '\n')
        return None
    (directory / f'{label}.stdout').write_bytes(run.stdout)
    (directory / f'{label}.stderr').write_bytes(run.stderr)
    save_json(directory / f'{label}.exit.json', run.returncode)
    return run


def clean(run):
    return run is not None and run.returncode == 0 and not run.stdout and not run.stderr


def expect_native(case, run, world):
    """Check normalized passive observations. Tuple numbers are actual allocator sites."""
    if run is None:
        return 'EQUIPMENT', 'native process could not be started or timed out'
    if run.returncode != 0 or run.stdout:
        return 'NONPASS', 'native exit or stdout'
    lines = run.stderr.decode(errors='replace').splitlines()
    if any(not line.startswith('R11 ') for line in lines):
        return 'NONPASS', 'unexpected guest stderr'
    trace = [line.removeprefix('R11 ').split() for line in lines]
    if any(not line for line in trace):
        return 'EQUIPMENT', 'observer produced an empty event'
    if any(line[0] == 'invalid-node' for line in trace):
        return 'NONPASS', 'observation references an unexpected allocation or extent'
    by_event = {}
    try:
        for event, *fields in trace:
            by_event.setdefault(event, []).append([int(value) for value in fields])
    except ValueError:
        return 'EQUIPMENT', 'observer did not produce numeric event fields'
    allocated = by_event.get('alloc', [])
    expected_io = {
        'first-none': [[1, 0, 1]],
        'second-none': [[1, 1, 0], [2, 0, 1]],
        'both-some': [[1, 1, 0], [2, 1, 0]],
    }[world]
    if not allocated:
        return 'NOT_OBSERVED', 'no calls passed through the wrapped guest allocator'
    if [row[:3] for row in allocated] != expected_io:
        return 'NONPASS', 'allocation/failure world'
    if any(len(row) != 4 or row[3] <= 0 for row in allocated):
        return 'NONPASS', 'invalid allocation extent'
    releases = {'first-none': [], 'second-none': [1], 'both-some': [2, 1]}[world]
    if by_event.get('free', []) != [[site] for site in releases]:
        return 'NONPASS', 'free sequence for the original allocations'
    both = world == 'both-some'
    initialized = sorted(releases)
    if initialized and not by_event.get('init'):
        return 'NOT_OBSERVED', 'no typed initialization observation'
    if [row[0] for row in by_event.get('init', [])] != initialized:
        return 'NONPASS', 'initialization sites'
    domain = {row[0]: row[1] for row in by_event.get('init', [])}
    if len(set(domain.values())) != len(initialized):
        return 'NONPASS', 'original domain correspondence'
    if any(row[2:] != [case['payloads'][row[0]-1], 0, 0] for row in by_event.get('init', [])):
        return 'NONPASS', 'initialized payload or initial link'
    if releases and any(key not in by_event for key in ('end','raw','finalize','release')):
        return 'NOT_OBSERVED', 'missing EndRoot/full raw/Domain/release observation'
    wanted = {
        'end': [[site, domain[site], case['payloads'][site-1], 0, 0] for site in releases],
        'raw': [[site, allocated[site-1][3]] for site in releases],
        'release': [[site, site, allocated[site-1][3]] for site in releases],
        'finalize': [[domain[site]] for site in releases],
        'change': [[1, 0, 0, 1, 2], [1, 1, 2, 0, 0]] if both else [],
        'producer-enter': [[1, 2, 2, domain[2]]] if both else [],
        'producer-return': [[2, 2, domain[2]]] if both else [],
        'producer-receive': [[2, 2, domain[2]]] if both else [],
        'terminal-enter': [[2, 2, domain[2]]] if both else [],
        'terminal-exit': [[]] if both else [],
    }
    if both and any(key not in by_event for key in
                    ('change','producer-enter','producer-return','terminal-enter')):
        return 'NOT_OBSERVED', 'missing head-link, producer or terminal observation'
    context = case['context']
    if both and context in {'accept', 'refuse'}:
        accepted = context == 'accept'
        if 'custody-policy' not in by_event or 'extract-new' not in by_event:
            return 'NOT_OBSERVED', 'missing custody policy or extraction observation'
        wanted.update({
            'custody-policy': [[1 if accepted else 2]],
            'recipient-enter': [[0]] if accepted else [],
            'recipient-packet': [[2, 2, domain[2]]] if accepted else [],
            'recipient-stored': [[1]] if accepted else [],
            'recipient-returned': [[1]] if accepted else [],
            'custody-packet': [[2, 2, domain[2]]] * 3 if accepted else [],
            'extract-new': [[0]],
            'extract-old': [[1 if accepted else 0]],
            'custody-none': [[0], [0]] if accepted else [[0]],
        })
    else:
        for key in ('custody-policy','recipient-enter','recipient-packet','recipient-stored',
                    'recipient-returned','custody-packet','extract-new','extract-old','custody-none'):
            wanted[key] = []
    for key, values in wanted.items():
        if by_event.get(key, []) != values:
            return 'NONPASS', f'{key}: observed {by_event.get(key, [])}, expected {values}'

    flow = [line[0] for line in trace if line[0] not in {'custody-packet','custody-none'}]
    if both:
        route = ['producer-enter','change','producer-return','producer-receive']
        if context == 'accept':
            route += ['custody-policy','recipient-enter','recipient-packet','recipient-stored',
                      'recipient-returned','extract-new','extract-old']
        elif context == 'refuse':
            route += ['custody-policy']
        route += ['terminal-enter','end','raw','finalize','release','free','terminal-exit']
        if context == 'refuse':
            route += ['extract-new','extract-old']
        route += ['end','raw','finalize','release','free']
        if flow != ['alloc','init','alloc','init','change'] + route:
            return 'NONPASS', 'producer, custody, terminal or cleanup event order'
    elif flow != (['alloc'] if world == 'first-none' else
                  ['alloc','init','alloc','end','raw','finalize','release','free']):
        return 'NONPASS', 'failure-world initialization or cleanup order'
    return 'PASS', None


def native(case, folder, compilers, observer):
    ident = case['id']
    guest = folder / 'guest.c'
    for family, executable in compilers.items():
        for level in ('O0', 'O2'):
            stage = f'{family}.{level}'
            if executable is None:
                result(ident, stage, 'EQUIPMENT', f'{family} unavailable')
                continue
            plain = folder / f'{stage}.plain'
            compiled = invoke(folder, f'{stage}.compile', [
                executable, *STRICT, f'-{level}', guest, '-o', plain])
            if not clean(compiled):
                result(ident, stage, 'EQUIPMENT' if compiled is None else 'NONPASS',
                       'strict C17 compile/link')
                continue
            plain_run = invoke(folder, f'{stage}.plain-run', [plain])
            if not clean(plain_run):
                result(ident, stage, 'EQUIPMENT' if plain_run is None else 'NONPASS',
                       'uninstrumented native exit/stdout/stderr')
                continue
            instrumented = folder / f'{stage}.observed'
            wrapped = invoke(folder, f'{stage}.observe-compile', [
                executable, *STRICT, f'-{level}', '-I', ROOT,
                f'-DNEWLANG_HEAP_OBSERVER="{observer}"',
                guest, ROOT / 'native_wrap.c', *WRAP, '-o', instrumented])
            if not clean(wrapped):
                result(ident, stage, 'EQUIPMENT', 'passive observer could not be built')
                continue
            for world, fail in WORLDS.items():
                env = dict(os.environ, R11_FAIL_ALLOCATION=str(fail))
                observed = invoke(folder, f'{stage}.{world}', [instrumented], env)
                status, detail = expect_native(case, observed, world)
                result(ident, f'{stage}.{world}', status, detail)


def paths_for_sink(folder, label):
    current = folder / f'{label}.existing.c'
    missing = folder / f'{label}.absent.c'
    current.write_bytes(SENTINEL)
    return current, missing


def closed(current, absent):
    return current.is_file() and current.read_bytes() == SENTINEL and not absent.exists()


def cli_case(case, compiler, evidence, compilers, observer):
    ident = case['id']
    folder = evidence / ident
    folder.mkdir()
    source = ROOT / case['source']
    check = invoke(folder, 'check', [compiler, '--check', source])
    raw = invoke(folder, 'stdout', [compiler, source])
    current, absent = paths_for_sink(folder, 'named')
    named = invoke(folder, 'named', [compiler, '--emit-c17-to', current, source])
    creation = invoke(folder, 'named-create', [compiler, '--emit-c17-to', absent, source])
    runs = (check, raw, named, creation)
    if any(run is None for run in runs):
        result(ident, 'CLI', 'EQUIPMENT', 'CLI invocation failed')
        return
    if case['kind'] == 'check-negative':
        if check.returncode == 0 or raw.stdout or not closed(current, absent):
            result(ident, 'CHECK-', 'STOP', 'invalid source accepted or C output affected')
        elif all(run.returncode == 3 and not run.stdout and run.stderr for run in runs):
            result(ident, 'CHECK-', 'REVIEW', 'refusal/no C observed, verify intended diagnostic locus')
        else:
            result(ident, 'CHECK-', 'NONPASS', 'expected CHECK rejection without C or clobber')
        return
    if not clean(check):
        result(ident, 'CHECK+', 'NONPASS', 'expected clean CHECK')
        result(ident, 'native', 'UNREACHED', 'CHECK did not succeed')
        return
    result(ident, 'CHECK+', 'PASS', 'ordinary CLI source-generated checked-owned state')
    if raw.returncode or raw.stderr or not raw.stdout or not clean(named) or not clean(creation):
        result(ident, 'C17', 'NONPASS', 'ordinary stdout or named emission failed')
        result(ident, 'native', 'UNREACHED', 'C17 not available')
        return
    if (not current.is_file() or not absent.is_file()
            or current.read_bytes() != raw.stdout or absent.read_bytes() != raw.stdout):
        result(ident, 'C17', 'NONPASS', 'stdout/named output disagree')
        result(ident, 'native', 'UNREACHED', 'C17 paths disagree')
        return
    (folder / 'guest.c').write_bytes(raw.stdout)
    result(ident, 'C17 emission', 'PASS')
    native(case, folder, compilers, observer)


def owned_cases(cases, selected, probe, head, folder):
    oracle = json.loads(OWNED.read_text())
    for case in cases:
        if case['id'] not in selected or case['kind'] != 'native':
            continue
        ident = case['id']
        if probe is None:
            result(ident, 'owned correspondence', 'NOT_RUN', 'public owned probe required')
            continue
        capture = invoke(folder, f'{ident}.correspondence', [
            probe, 'inspect', head, ROOT / case['source'], MANIFEST, ident, OWNED])
        if capture is None:
            result(ident, 'owned correspondence', 'EQUIPMENT', 'probe invocation failed')
        elif capture.returncode:
            result(ident, 'owned correspondence', 'NONPASS', 'public owned probe declined or failed')
        else:
            result(ident, 'owned correspondence', 'REVIEW', 'audit actual observations against frozen oracle')
    stopped = False
    for mutation in oracle['mutations']:
        if mutation['control'] not in selected:
            continue
        ident = mutation['id']
        if stopped:
            result(ident, mutation['row'], 'NOT_RUN', 'earlier STOP')
            continue
        if probe is None:
            result(ident, mutation['row'], 'NOT_RUN', 'public owned mutation probe required')
            continue
        source = ROOT / next(case['source'] for case in cases if case['id'] == mutation['control'])
        current, absent = paths_for_sink(folder, ident)
        receipt = invoke(folder, ident, [probe, 'mutate', head, source, OWNED, ident, current, absent])
        if receipt is None:
            result(ident, mutation['row'], 'EQUIPMENT', 'owned mutation probe could not run')
        elif receipt.returncode == 3 and not receipt.stdout and receipt.stderr and closed(current, absent):
            result(ident, mutation['row'], 'REVIEW', 'audit actual mutation/rejection and control transcript')
        elif receipt.returncode == 0 or receipt.stdout or not closed(current, absent):
            result(ident, mutation['row'], 'STOP', 'forged candidate accepted or C sink affected')
            stopped = True
        else:
            result(ident, mutation['row'], 'NONPASS', 'owned mutation did not reach a valid refusal')


def compiler_oom(compiler, cc, evidence, mode):
    if cc is None:
        result('compiler-allocation-failure', 'T15', 'EQUIPMENT', 'GCC for glibc preload build unavailable')
        return
    interposer = evidence / 'compiler_oom.so'
    build = invoke(evidence, 'oom-build', [
        cc, *STRICT, '-fPIC', '-shared', ROOT / 'compiler_oom.c', '-o', interposer])
    if not clean(build):
        result('compiler-allocation-failure', 'T15', 'EQUIPMENT', 'could not build glibc preload')
        return
    source = ROOT / 'cases/pairs-30-accept.nl'
    for operation in ('check', 'stdout', 'named'):
        survey = evidence / operation
        survey.mkdir()

        def attempt(folder, ordinal):
            target = folder / 'existing.c'
            if operation == 'named':
                target.write_bytes(SENTINEL)
            command = {
                'check': [compiler, '--check', source],
                'stdout': [compiler, source],
                'named': [compiler, '--emit-c17-to', target, source],
            }[operation]
            env = dict(os.environ, LD_PRELOAD=str(interposer), R11_COMPILER_ALLOC=str(ordinal))
            run = invoke(folder, 'trial', command, env)
            return run, target

        base, target = attempt(survey, 0)
        count_match = OOM_COUNT.search(base.stderr) if base is not None else None
        if not count_match:
            result('compiler-allocation-failure', operation, 'EQUIPMENT', 'no compiler allocator count')
            continue
        if base.returncode != 0:
            result('compiler-allocation-failure', operation, 'UNREACHED', 'uninjected control failed')
            continue
        count = int(count_match[1])
        if count < 3:
            result('compiler-allocation-failure', operation, 'EQUIPMENT', 'too few observed allocator calls')
            continue
        control = target.read_bytes() if operation == 'named' else base.stdout
        if operation != 'check' and (not control or control == SENTINEL):
            result('compiler-allocation-failure', operation, 'NONPASS', 'uninjected control produced no C')
            continue
        ordinals = range(1, count + 1) if mode == 'all' else sorted({1, (count+1)//2, count})
        for ordinal in ordinals:
            folder = survey / str(ordinal)
            folder.mkdir()
            observed, target = attempt(folder, ordinal)
            stage = f'{operation}.{ordinal}'
            if observed is None:
                status, note = 'EQUIPMENT', 'compiler failed to run or timed out'
            elif OOM_INJECTED not in observed.stderr:
                status, note = 'NOT_OBSERVED', 'allocator refusal not reached'
            else:
                output = target.read_bytes() if target.is_file() else None
                refuses = observed.returncode > 0 and not observed.stdout
                no_clobber = operation != 'named' or (
                    output == SENTINEL and all(path == target or path.name.startswith('trial.')
                                               for path in folder.iterdir()))
                complete = observed.returncode == 0 and (
                    output if operation == 'named' else observed.stdout) == control
                if refuses and no_clobber:
                    status, note = 'REVIEW', 'actual ENOMEM, no partial C; check stage and diagnostic'
                elif complete:
                    status, note = 'REVIEW', 'complete unchanged result; review recoverable allocation'
                else:
                    status, note = 'NONPASS', 'ENOMEM caused a crash, changed output, or sink damage'
            result('compiler-allocation-failure', stage, status, note)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--verify', action='store_true', help='verify the frozen inventory without compiling it')
    parser.add_argument('--head', help='full exact public HEAD designated by C')
    parser.add_argument('--checkout', type=Path, help='checkout used for the actual compiler build')
    parser.add_argument('--compiler', type=Path, help='ordinary newlangc built from --checkout')
    parser.add_argument('--evidence', type=Path, help='new directory for immutable first-run raw results')
    parser.add_argument('--case', action='append', help='run a named subset, leaving others NOT_RUN')
    parser.add_argument('--gcc', default='gcc')
    parser.add_argument('--clang', default='clang')
    parser.add_argument('--observer', type=Path, default=ROOT / 'native_observer.h')
    parser.add_argument('--owned-probe', type=Path)
    parser.add_argument('--oom', choices=('none', 'sample', 'all'), default='all')
    args = parser.parse_args()
    cases = verify()
    if args.verify:
        print(f'{len(cases)} frozen sources, {len(ROWS)} row labels; all pairwise obligations satisfied')
        return 0
    if not args.head or not re.fullmatch(r'[0-9a-f]{40}', args.head):
        parser.error('the full --head supplied by C is required')
    if not args.checkout or not args.compiler or not args.evidence:
        parser.error('--checkout, --compiler and a new --evidence directory are required')
    revision = subprocess.check_output(['git', '-C', args.checkout, 'rev-parse', 'HEAD'], text=True).strip()
    if revision != args.head:
        parser.error('--checkout must match the exact --head')
    if subprocess.check_output(['git', '-C', args.checkout, 'status', '--porcelain', '--untracked-files=no']):
        parser.error('tracked checkout differs from the designated HEAD')
    known = {case['id'] for case in cases}
    selected = set(args.case) if args.case else {
        case['id'] for case in cases if not case.get('supplemental')}
    if selected - known:
        parser.error('unknown --case: ' + ', '.join(sorted(selected - known)))
    compiler = args.compiler.resolve()
    if not os.access(compiler, os.X_OK):
        parser.error('--compiler must be executable')
    evidence = args.evidence.resolve()
    evidence.mkdir()
    compilers = {'gcc': shutil.which(args.gcc), 'clang': shutil.which(args.clang)}
    observer = args.observer.resolve()
    probe = args.owned_probe.resolve() if args.owned_probe else None
    save_json(evidence / 'run.json', dict(
        head=args.head, checkout=str(args.checkout.resolve()), compiler=str(compiler),
        compiler_sha256=sha(compiler), manifest_sha256=sha(MANIFEST), observer_sha256=sha(observer),
        owned_probe_sha256=sha(probe) if probe else None,
        cases=sorted(selected), oom=args.oom, compilers=compilers,
        owned_oracle_sha256=sha(OWNED)))
    for family, executable in compilers.items():
        if executable:
            invoke(evidence, f'{family}-version', [executable, '--version'])
    invoke(evidence, 'newlangc-version', [compiler, '--version'])

    try:
        stopped = False
        for case in cases:
            if case['id'] in selected and not stopped:
                cli_case(case, compiler, evidence, compilers, observer)
                stopped = REPORT[-1]['status'] == 'STOP'
            else:
                detail = 'earlier STOP' if stopped else (
                    'supplemental case' if case.get('supplemental') else 'subset selected')
                result(case['id'], 'suite', 'NOT_RUN', detail)
        owned = evidence / 'owned'
        owned.mkdir()
        if stopped:
            result('owned', 'correspondence and mutations', 'NOT_RUN', 'earlier STOP')
        else:
            owned_cases(cases, selected, probe, args.head, owned)
        if any(entry['status'] == 'STOP' for entry in REPORT):
            result('compiler-allocation-failure', 'T15', 'NOT_RUN', 'earlier STOP')
        elif args.oom != 'none':
            oom = evidence / 'oom'
            oom.mkdir()
            compiler_oom(compiler, compilers['gcc'], oom, args.oom)
        else:
            result('compiler-allocation-failure', 'T15', 'NOT_RUN', 'disabled in this run')
    finally:
        save_json(evidence / 'results.json', REPORT)
    counts = Counter(entry['status'] for entry in REPORT)
    print(json.dumps(counts, sort_keys=True))
    return 1 if ('NONPASS' in counts or 'STOP' in counts) else int(set(counts) != {'PASS'}) * 2


if __name__ == '__main__':
    sys.exit(main())
