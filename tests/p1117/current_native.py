"""Current checked IF native cases with the original source and ownership controls."""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

compiler, probe, raw_arg, host, sanitizer = sys.argv[1:]
data = Path(__file__).resolve().parent
sys.path.insert(0, str(data.parent / "p2143"))
from scalar_native import positive

raw = Path(raw_arg).resolve()
raw.mkdir(parents=True, exist_ok=True)
freeze = json.loads((data / "freeze-v8.json").read_bytes())

# The frozen oracle retains the original refusal for 10. The current ordinary
# lexical loan composes with the same predicate and direct helper.
cases = {
    "01-equality": (0, 0, [(77, 129), (76, 222), (78, 222)]),
    "02-less-than": (0, 0, [(23, 113), (24, 247), (26, 247)]),
    "04-wrong-operand": (3, 3, []),
    "05-wrong-arms": (3, 3, []),
    "06-wrong-actual": (3, 3, []),
    "07-p1115-loop-control": (0, 0, []),
    "08-known-bool-control": (0, 0, []),
    "09-wide-equality": (0, 0, [(1, 211), (257, 134), (258, 211)]),
    "10-unsupported-effect": (0, 0, []),
    "12-direct-return": (0, 0, [(259, 154), (260, 219), (261, 219)]),
    "13-direct-tail": (0, 0, [(1, 217), (1025, 136), (1026, 217)]),
}
case_sources = {name: data / "sources" / f"{name}.nl" for name in cases}
control_sources = (
    data / "sources/03-known-control.nl",
    data / "sources/11-unsupported-two-arguments.nl",
)
for source in (*case_sources.values(), *control_sources, data / "probe.c"):
    name = source.relative_to(data).as_posix()
    if hashlib.sha256(source.read_bytes()).hexdigest() != freeze["files"].get(name):
        raise SystemExit(f"P1117 current input SHA-256 mismatch: {name}")

rows = []
def run(args, label):
    args = list(map(str,args))
    p = subprocess.run(args,capture_output=True,timeout=90)
    prefix = raw / ('%03d-' % (len(rows)+1)+label)
    prefix.with_suffix('.out').write_bytes(p.stdout)
    prefix.with_suffix('.err').write_bytes(p.stderr)
    rows.append({'label':label,'command':args,'returncode':p.returncode,
                 'stdout_sha256':hashlib.sha256(p.stdout).hexdigest(),
                 'stderr_sha256':hashlib.sha256(p.stderr).hexdigest()})
    (raw/'observations.json').write_text(json.dumps(rows,indent=2)+'\n')
    print(label,p.returncode,p.stderr.decode(errors='replace').strip(),flush=True)
    return p

for name, (check_status, c17_status, runtime) in cases.items():
    source = case_sources[name]
    check = run([compiler,'--check',source],name+'-check')
    emitted = run([compiler,source],name+'-c17')
    assert (check.returncode, emitted.returncode) == (check_status, c17_status), name
    expected = c17_status
    assert bool(emitted.stdout) == (expected == 0)
    output = raw/(name+'-named.c')
    sentinel = b'P1117 preserved named bytes\x00\xff\n'
    output.write_bytes(sentinel)
    before = output.stat()
    named = run([compiler,'--emit-c17-to',output,source],name+'-named')
    assert named.returncode == expected
    if expected:
        assert not named.stdout and output.read_bytes() == sentinel
        assert (before.st_ino,before.st_mtime_ns) == (output.stat().st_ino,output.stat().st_mtime_ns)
    else:
        assert output.read_bytes() == emitted.stdout
    observed = run([probe,source],name+'-owned')
    assert observed.returncode == 0
    if runtime:
        assert b'bool_known=0 node_known=0' in observed.stdout
        assert b'actual checked consumer=1' in observed.stdout
    if expected:
        continue
    for variant in ['raw','passive']:
        if variant == 'passive' and not runtime:
            continue
        text = emitted.stdout.decode()
        if variant == 'passive':
            args, results = zip(*runtime)
            header = '#include <assert.h>\n#include <stdio.h>\n#include <stdlib.h>\n'
            header += 'static const size_t p1117_args[] = {'+','.join(map(str,args))+'};\n'
            header += 'static const unsigned p1117_results[] = {'+','.join(map(str,results))+'};\n'
            header += '''static size_t p1117_entered, p1117_returned;
static void p1117_finish(void) { assert(p1117_entered == sizeof(p1117_args)/sizeof(*p1117_args)); assert(p1117_returned == p1117_entered); puts("P1117 runtime true/false results PASS"); }
static void p1117_input(size_t arg) { assert(p1117_entered == p1117_returned); assert(p1117_entered < sizeof(p1117_args)/sizeof(*p1117_args)); assert(arg == p1117_args[p1117_entered]); if (!p1117_entered) assert(atexit(p1117_finish)==0); ++p1117_entered; }
static uint8_t p1117_output(uint8_t value) { assert(p1117_returned+1 == p1117_entered); assert(value == p1117_results[p1117_returned]); printf("P1117 actual quantity=%zu result=%u\\n",p1117_args[p1117_returned],(unsigned)value); ++p1117_returned; return value; }
'''
            pattern = r'(static uint8_t nl_fn_\d+\((?:const )?size_t (nl_local_\d+)\)\n\{\n)(.*?)(^\})'
            def observe(m):
                body, returns = re.subn(r'\breturn ([^;\n]+);',r'return p1117_output(\1);',m[3])
                assert returns == 1
                return m[1]+f'    p1117_input({m[2]});\n'+body+m[4]
            text, count = re.subn(pattern,observe,text,flags=re.S|re.M)
            assert count == 1
            text = text.replace('#include <stdint.h>','#include <stdint.h>\n#include <stddef.h>\n'+header,1)
        c = raw/(name+'-'+variant+'.c')
        c.write_text(text)
        for opt in ['-O0','-O2']:
            label = name+'-'+Path(host).name+'-'+variant+opt
            exe = raw/label
            flags = ['-std=c17','-Wall','-Wextra','-Wpedantic','-Werror',opt]
            if sanitizer != 'none':
                flags += ['-fsanitize='+sanitizer,'-fno-sanitize-recover=all','-fno-omit-frame-pointer','-fno-pie','-no-pie']
            built = run([host,*flags,c,'-o',exe],label+'-build')
            assert built.returncode == 0
            native = run([exe],label+'-native')
            assert native.returncode == 0 and not native.stderr
            if variant == 'passive':
                assert b'runtime true/false results PASS' in native.stdout
            exe.unlink()

flags = [] if sanitizer == "none" else [
    "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
]
with TemporaryDirectory() as folder:
    work = Path(folder)
    first, second = control_sources
    for source in (first, second):
        assert run([probe, source], source.stem + "-owned").returncode == 0
    positive(compiler, host, flags, work, first, ("main",),
             ["call main", "local 43", "local 1", "local 149"])
    positive(compiler, host, flags, work, second, ("main", "select_two"),
             ["call main", "call select_two 1 257", "return select_two 134", "local 134"])
    reversed_actuals = work / "reversed-actuals.nl"
    reversed_actuals.write_text(second.read_text().replace(
        "select_two(usize(1), usize(257))", "select_two(usize(257), usize(1))"))
    positive(compiler, host, flags, work, reversed_actuals, ("main", "select_two"),
             ["call main", "call select_two 257 1", "return select_two 211", "local 211"])
print("P1117 current predicate/IF cases passed")
