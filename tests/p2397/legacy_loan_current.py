"""Run the frozen tests with the current expectations."""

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
         "'read_authority':('P3-TYPE-MISMATCH','registration')"),
        ("'wrong_field_type':('NODE-LINK-FIELD-PROFILE','registration')",
         "'wrong_field_type':('P3-TYPE-MISMATCH','registration')"),
        # Both sources are native now (#2476). The nodes are in source order; -1 is None.
        ("assert rejected.returncode==4 and not rejected.stdout and case['expected_diagnostic'] in rejected.stderr,rejected",
         "assert rejected.returncode==0 and not rejected.stderr,rejected\n"
         "        final={'four_roots':'0: -1 22\\n1: 2 11\\n2: 1 33\\n3: -1 44\\n',"
         "'third_write':'0: -1 22\\n1: -1 11\\n2: 1 33\\n'}[name]\n"
         "        sys.path.insert(0,str(folder.parent/'p2476'))\n"
         "        from run import observed as nodes_at_end\n"
         "        with tempfile.TemporaryDirectory(prefix='p572-native-') as tmp:\n"
         "            c=Path(tmp)/'a.c';exe=Path(tmp)/'a'\n"
         "            c.write_text(nodes_at_end(rejected.stdout,['next','payload'],['next'],final.count(':')))\n"
         "            for opt in ['-O0','-O2']:\n"
         "                built=run([cc,'-std=c17','-Wall','-Wextra','-Wpedantic','-Werror',opt,*flags,str(c),'-o',str(exe)])\n"
         "                assert built.returncode==0,built.stderr\n"
         "                ran=run([str(exe)]);assert ran.returncode==0 and not ran.stderr and ran.stdout==final,(name,opt,ran)"),
    ),
    "p628": (
        ("else ('unsupported', 'LOCAL-LOAN-PROFILE')",
         "else ('semantic', 'P3-TYPE-MISMATCH')"),
        ("'rollback=PASS artifact=NULL' if name == 'wrong_quantity.nl' else 'state=UNCHANGED semantic=NOT_ENTERED artifact=NULL'",
         "'rollback=PASS artifact=NULL'"),
    ),
    # A node and an ordinary product in one program are native now (#2429).
    "p761": (
        ("'negative_wrong_self':'REC-SELF-TARGET'", "'negative_wrong_self':'P5-FIELD-TYPE'"),
        ("emit.returncode==(3 if negative else 4) and not check.stdout and not emit.stdout",
         "emit.returncode==(3 if negative else 0) and not check.stdout and bool(emit.stdout)!=negative"),
        ("assert not check.stderr and b'V1-BACKEND-UNSUPPORTED' in emit.stderr",
         "assert not check.stderr and not emit.stderr"),
        ("assert target.read_bytes()==sentinel if exists else not target.exists()",
         "assert (target.read_bytes()==emit.stdout if not negative else\n"
         "           target.read_bytes()==sentinel if exists else not target.exists())\n"
         "   if not exists:target.unlink(missing_ok=True)"),
        ("mixed C17/native remains unsupported", "tests/p2429/links.py runs the C17"),
    ),
}
SCRIPTS = {"p761": "cli.py"}


def main():
    family = sys.argv.pop(1)
    runner = TESTS / family / SCRIPTS.get(family, "native_test.py")
    source = runner.read_text()
    for old, new in CHANGES[family]:
        assert source.count(old) == 1, (runner, old)
        source = source.replace(old, new)
    sys.argv[0] = str(runner)
    exec(compile(source, str(runner), "exec"),
         {"__file__": str(runner), "__name__": "__main__"})


if __name__ == "__main__":
    main()
