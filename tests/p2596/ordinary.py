"""What had a route of its own goes by the ordinary one: Array<Option<u8>,4>, the C of a coordinate, a main of unit."""

from pathlib import Path
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
TESTS = HERE.parent
sys.path.insert(0, str(TESTS / "p2331"))
from run import native, reject, run, success


def main(compiler, faults, host, sanitizer):
    with TemporaryDirectory(prefix="p2596-ordinary-") as tmp:
        root = Path(tmp)

        def case(path):
            directory = root / "-".join(path.with_suffix("").parts[-3:])
            directory.mkdir()
            return directory

        for path in (
            *sorted((HERE / "ordinary").glob("*.nl")),
            TESTS / "p534/original.nl", TESTS / "p534/two_some.nl",
            TESTS / "p534/wrong_variant.nl", TESTS / "p541/two_roots.nl",
            TESTS / "p541/second_nonleaf.nl",
            *(TESTS / "p791/sources" / (name + ".nl") for name in (
                "one", "two", "copy_array", "indirect", "option_function",
                "standalone_option")),
        ):
            native(compiler, host, sanitizer, path, case(path))

        for name, code in (
            ("p534/arity3", "ARRAY-INITIALIZER-ARITY"),
            ("p534/arity5", "ARRAY-INITIALIZER-ARITY"),
            ("p534/wrong_type", "ARRAY-ELEMENT-TYPE"),
            ("p534/payloadless_some", "P6-CONSTRUCTOR-SHAPE"),
            ("p534/unknown_variant", "P6-UNKNOWN-VARIANT"),
            ("p541/second_arity3", "ARRAY-INITIALIZER-ARITY"),
            ("p541/second_arity5", "ARRAY-INITIALIZER-ARITY"),
            ("p541/second_wrong_type", "ARRAY-ELEMENT-TYPE"),
            ("p791/sources/arity3", "ARRAY-INITIALIZER-ARITY"),
            ("p791/sources/arity5", "ARRAY-INITIALIZER-ARITY"),
            ("p791/sources/wrong_type", "ARRAY-ELEMENT-TYPE"),
        ):
            path = TESTS / (name + ".nl")
            reject(compiler, path, case(path), code)

        # No specification has array_element. Its diagnosis tells what to write.
        for name in ("p2045/two", "p2050/present", "p2058/update"):
            path = TESTS / (name + ".nl")
            reject(compiler, path, case(path), "P3-UNKNOWN-CALLEE",
                   b"element(array_span(r), i)")

        # A main that gives a number is a function. It does not start a program.
        number = root / "number.nl"
        number.write_text("fn main() -> usize { usize(7) }\n")
        assert not success(compiler, "--check", number)
        refused = run(compiler, number)
        assert refused.returncode == 4 and not refused.stdout, refused
        assert b"[V1-BACKEND-UNSUPPORTED]" in refused.stderr, refused
        assert b"main" in refused.stderr and b"unit" in refused.stderr, refused

        # Each failure of the host keeps the named output as it was. The second
        # has a helper, and the third writes twice.
        for number, name in enumerate(("p791/sources/two", "p1738/source/guarded-delegated-reversed",
                                       "p1738/source/sequential-named")):
            kept = run(faults, TESTS / (name + ".nl"), root / f"fault-{number}.c")
            assert kept.returncode == 0 and b"recovery=PASS" in kept.stdout, kept


if __name__ == "__main__":
    main(*sys.argv[1:])
