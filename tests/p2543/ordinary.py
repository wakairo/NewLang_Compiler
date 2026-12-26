"""Older tests name programs that a specialized emitter leaves. The ordinary
emitter takes them (#2543): CHECK accepts, the C is strict and it runs."""

from pathlib import Path
import subprocess


def runs(compiler, host, sanitizer, source):
    def call(*command):
        result = subprocess.run([str(part) for part in command], capture_output=True, timeout=120)
        assert result.returncode == 0 and not result.stdout and not result.stderr, result

    source = Path(source)
    generated, binary = source.with_suffix(".ordinary.c"), source.with_suffix(".ordinary")
    call(compiler, "--check", source)
    call(compiler, "--emit-c17-to", generated, source)
    # A program may compare a value with itself.
    flags = ["-std=c17", "-O1", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-Wno-tautological-compare"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    call(host, *flags, generated, "-o", binary)
    call(binary)
    print(source.stem, "taken by the ordinary emitter, C17 and native", flush=True)
