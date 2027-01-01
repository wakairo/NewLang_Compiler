"""GCC PR ipa/114207: supported compilers keep the store, older GCC is refused."""

import pathlib
import subprocess
import sys
import tempfile

from before_guard import GCC_GUARD, without_guard

sys.path.append(str(pathlib.Path(__file__).resolve().parents[1] / "support"))
from parts import COUNT, part  # noqa: E402

compiler, cc, sanitizer = sys.argv[1:]
source = pathlib.Path(__file__).with_name("pointer_store.nl")
flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
if sanitizer != "none":
    flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, timeout=60)


def preprocess(path, major, minor):
    """Preprocess only the guard, as if the C compiler were that GCC."""
    return run(cc, "-E", "-P", "-w", "-U__clang__", "-U__GNUC__",
               "-U__GNUC_MINOR__", f"-D__GNUC__={major}",
               f"-D__GNUC_MINOR__={minor}", str(path))


with tempfile.TemporaryDirectory() as directory:
    root = pathlib.Path(directory)
    generated = root / "program.c"
    emitted = run(compiler, str(source))
    assert emitted.returncode == 0, emitted.stderr
    generated.write_text(emitted.stdout, encoding="utf-8")

    for level in ("-O0", "-O2", "-O3", "-Os"):
        program = root / f"program{level}"
        built = run(cc, *flags, level, str(generated), "-o", str(program))
        assert built.returncode == 0, (level, built.stderr)
        result = run(str(program))
        assert result.returncode == 0, (level, result.returncode, result.stderr)

    # Preprocess the guard alone, because host headers may not suit the fake
    # version numbers.
    guard = root / "guard.c"
    guard.write_bytes(GCC_GUARD)
    for major, minor, accepted in (
            (11, 5, False), (12, 5, False), (13, 3, False), (13, 5, False),
            (14, 1, False), (14, 2, True), (15, 0, True), (16, 2, True)):
        result = preprocess(guard, major, minor)
        assert (result.returncode == 0) == accepted, (major, minor, result)
        if not accepted:
            assert "GCC 14.2 or later" in result.stderr, result.stderr

# Several emitters write their own first lines. Every source in the test tree
# that yields C must yield the guard, so a new emitter cannot leave it out.
emitted_count = 0
for path in part(sorted(source.parents[1].rglob("*.nl"))):
    # The longest, p2492/adler32.nl, needs 6 s with UBSan on a quiet machine,
    # but once passed 60 s on a slow and busy one. Its speed is not the matter
    # here.
    c17 = subprocess.run([compiler, str(path)], stdout=subprocess.PIPE,
                         stderr=subprocess.DEVNULL, timeout=180).stdout
    if c17:
        without_guard(c17)
        emitted_count += 1
assert emitted_count * COUNT > 1000, emitted_count
