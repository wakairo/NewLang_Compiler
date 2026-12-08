"""Run the existing exhaustive failpoint sweep for each new caller-state shape."""

from pathlib import Path
import subprocess
import sys


def main(executable, *sources):
    executable = Path(executable).resolve()
    for source in sources:
        source = Path(source).resolve()
        subprocess.run([executable, "rollback", source], check=True)
        print(f"exhaustive rollback/no-clobber: {source.name}")


if __name__ == "__main__":
    main(*sys.argv[1:])
