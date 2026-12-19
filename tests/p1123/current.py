"""Keep the C220 freeze and qualify the newly supported flat-header control."""

from hashlib import sha256
from pathlib import Path
import re


HERE = Path(__file__).resolve().parent
FROZEN = HERE / "run.py"
ANCHOR = "for case,e in oracle['negative'].items():"
original = FROZEN.read_bytes()
assert sha256(original).hexdigest() == (
    "3c6c305a1c796f53daf15e3fb4f38880ac25b7e836495aaafe881f8c9182da6c"
)
source = original.decode()
assert source.count(ANCHOR) == 1
# The original runner still verifies every byte in freeze.json and checks all
# remaining refusals and prior native results. Project the old flat-header
# limitation and the current, later refusal of the writing Break.
current = source.replace(ANCHOR, """previous = oracle['negative'].pop('05-flat-header-control')
assert previous == dict(parse=0, check=0, emit=4, diagnostic='V1-BACKEND-UNSUPPORTED')
previous = oracle['negative']['07-extra-source-continue']
assert previous == dict(parse=0, check=3, emit=3, diagnostic='P14-LOOP-PRECISION')
oracle['negative']['07-extra-source-continue'] = dict(previous, diagnostic='P6-JOIN-PRECISION')
""" + ANCHOR, 1)
scope = {"__file__": str(FROZEN), "__name__": "__main__"}
exec(compile(current, str(FROZEN) + ":#2331-current", "exec"), scope)

run = scope["run"]
compiler, raw = scope["compiler"], scope["raw"]
case = HERE / "sources" / "05-flat-header-control.nl"
checked = run([compiler, "--check", case], "flat-current-check")
assert checked.returncode == 0 and not checked.stdout and not checked.stderr
emitted = run([compiler, case], "flat-current-emit")
assert emitted.returncode == 0 and emitted.stdout and not emitted.stderr
generated = raw / "flat-current.c"
generated.write_bytes(b"previous output\n")
named = run([compiler, "--emit-c17-to", generated, case], "flat-current-named")
assert named.returncode == 0 and not named.stdout and not named.stderr
assert generated.read_bytes() == emitted.stdout

# Read the actual generated u8 Copy after the original loop.
observed, count = re.subn(
    r"^(    const uint8_t (nl_local_\d+) = nl_loop_value_\d+;)$",
    r"\1\n    if (\2 != 199) abort();",
    emitted.stdout.decode(), flags=re.M,
)
assert count == 1
watched = raw / "flat-current-observed.c"
watched.write_text("#include <stdlib.h>\n" + observed)
flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
sanitizer = scope["sanitizer"]
if sanitizer != "none":
    flags.extend((
        "-fsanitize=" + sanitizer, "-fno-sanitize-recover=all",
        "-fno-omit-frame-pointer", "-fno-pie", "-no-pie",
    ))
for host in dict.fromkeys((scope["gcc"], scope["clang"])):
    for optimization in ("-O0", "-O2"):
        for input_file in (generated, watched):
            tag = f"{input_file.stem}-{Path(host).name}{optimization}"
            binary = raw / tag
            build = run([host, *flags, optimization, input_file, "-o", binary], tag + "-build")
            assert build.returncode == 0 and not build.stderr, build
            native = run([binary], tag + "-native")
            assert native.returncode == 0 and not native.stdout and not native.stderr, native
            binary.unlink()
