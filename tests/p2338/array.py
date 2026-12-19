"""Exercise ordinary fixed Array values and their scoped element operations."""

from pathlib import Path
import resource
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "p2331"))
from run import native, reject


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2338-array-") as tmp:
        root = Path(tmp)

        def case(name):
            directory = root / name
            directory.mkdir()
            return directory

        for name in (
            "array4-copy", "array4-span", "array-u8-2", "array-empty",
            "array-empty-at-end", "array-nested", "array-option-replace",
            "array-update-exact", "array-update-bound", "by-value-array",
            "guarded-index-named", "array-bound-element", "ordered-subspan-read",
            "ordered-subspan-replace",
        ):
            native(compiler, host, sanitizer, HERE / (name + ".nl"), case(name))

        for name, code in (
            ("array-oob", "SPAN-ELEMENT-BOUNDS"),
            ("array-subspan-oob", "SPAN-SUBSPAN-BOUNDS"),
            ("array-other-index", "SPAN-ELEMENT-BOUNDS"),
            ("array-read-mode", "P3-WRITE-REF-REQUIRED"),
            ("array-element-escape", "P8-EXIT-DEPENDENCY"),
            ("array-span-escape", "P8-EXIT-DEPENDENCY"),
            ("array-wrong-count", "ARRAY-INITIALIZER-ARITY"),
            ("array-wrong-extent", "P3-TYPE-MISMATCH"),
            ("array-wrong-member", "ARRAY-ELEMENT-TYPE"),
            ("guarded-replace", "P7-SINGULAR-REF-PRECISION"),
        ):
            reject(compiler, HERE / (name + ".nl"), case(name), code)


if __name__ == "__main__":
    main(*sys.argv[1:])
