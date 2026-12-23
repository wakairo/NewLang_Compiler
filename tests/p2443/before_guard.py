"""Run newlangc and give back the C it emitted before the GCC guard was added.

Older tests compare generated C byte for byte with what was reviewed then.
This keeps those references: it takes off the guard, and only the guard, after
checking that it is the first three lines, word for word, and appears once.
"""

import os
import pathlib
import stat
import subprocess
import sys

GCC_GUARD = (
    b"#if defined(__GNUC__) && !defined(__clang__) && "
    b"(__GNUC__ < 14 || (__GNUC__ == 14 && __GNUC_MINOR__ < 2))\n"
    b'#error "NewLang C17 requires GCC 14.2 or later, or Clang; '
    b'older GCC can miscompile valid C (PR114207)"\n'
    b"#endif\n")


def without_guard(c17):
    assert c17.startswith(GCC_GUARD), "generated C does not start with the GCC guard"
    assert c17.count(GCC_GUARD) == 1, "generated C repeats the GCC guard"
    return c17[len(GCC_GUARD):]


def main(compiler, *arguments):
    if stat.S_ISCHR(os.fstat(1).st_mode):
        # /dev/full and the like test how newlangc itself meets a failed write.
        os.execv(compiler, [compiler, *arguments])
    # Python would undo a SIGXFSZ setting that the file-size tests rely on.
    result = subprocess.run([compiler, *arguments], stdout=subprocess.PIPE,
                            restore_signals=False)
    output = result.stdout
    if result.returncode == 0:
        if "--emit-c17-to" in arguments:
            named = pathlib.Path(arguments[arguments.index("--emit-c17-to") + 1])
            named.write_bytes(without_guard(named.read_bytes()))
        elif not {"--check", "--help", "--version"} & set(arguments):
            output = without_guard(output)
    sys.stdout.buffer.write(output)
    return result.returncode


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
