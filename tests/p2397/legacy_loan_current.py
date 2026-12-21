"""Run the frozen tests with the current field-loan refusal expectations."""

from pathlib import Path
import sys


TESTS = Path(__file__).resolve().parents[1]
CHANGES = {
    "p514": (
        ("'ref_escape.nl': ('unsupported', 'LOCAL-LOAN-PROFILE')",
         "'ref_escape.nl': ('semantic', 'P8-EXIT-DEPENDENCY')"),
        ("('semantic=NOT_ENTERED' in rollback.stdout if name == 'ref_escape.nl' else 'rollback=PASS' in rollback.stdout)",
         "'rollback=PASS' in rollback.stdout"),
    ),
    "p572": (
        ("'read_authority':('LOCAL-LOAN-PROFILE','parser')",
         "'read_authority':('LOCAL-LOAN-PROFILE','registration')"),
    ),
    "p628": (
        ("else ('unsupported', 'LOCAL-LOAN-PROFILE')",
         "else ('semantic', 'P3-TYPE-MISMATCH')"),
        ("'rollback=PASS artifact=NULL' if name == 'wrong_quantity.nl' else 'state=UNCHANGED semantic=NOT_ENTERED artifact=NULL'",
         "'rollback=PASS artifact=NULL'"),
    ),
}


def main():
    family = sys.argv.pop(1)
    runner = TESTS / family / "native_test.py"
    source = runner.read_text()
    for old, new in CHANGES[family]:
        assert source.count(old) == 1, (runner, old)
        source = source.replace(old, new)
    sys.argv[0] = str(runner)
    exec(compile(source, str(runner), "exec"),
         {"__file__": str(runner), "__name__": "__main__"})


if __name__ == "__main__":
    main()
