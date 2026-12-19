"""Exercise the same evaluated order on ordinary operations and loop edges."""

from pathlib import Path
import resource
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "p2331"))
from run import native, reject


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2338-") as tmp:
        root = Path(tmp)
        for name in (
            "branch-u32", "checked-distance", "copy-reversed", "early-return",
            "loop-i32", "loop-u32", "loop-u8", "loop-usize", "widened-loop",
            "both-continues",
        ):
            directory = root / name
            directory.mkdir()
            native(compiler, host, sanitizer, HERE / (name + ".nl"), directory)

        for name in (
            "after-join", "call-change", "equals-overflow", "false-edge",
            "foreign-upper", "inclusive-overflow", "mutated", "no-guard",
            "other-value", "signed-distance", "wrong-continue-guard",
        ):
            directory = root / name
            directory.mkdir()
            code = ("USIZE-SUBTRACTION-PRECISION" if name == "foreign-upper"
                    else "INTEGER-ARITHMETIC-PRECISION")
            reject(compiler, HERE / (name + ".nl"), directory, code)


if __name__ == "__main__":
    main(*sys.argv[1:])
