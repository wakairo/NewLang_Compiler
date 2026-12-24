"""Actual-source receiver, independent checked probe, and the memory trace of the native program (#2476)."""
import pathlib
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "p2476"))
from heap_trace import (RELEASE, SOME, TARGET, WRITE, after, before, broken, change, check, free, instead)  # noqa: E402

compiler, probe, cc, fixture, sanitizer = sys.argv[1:]
source = pathlib.Path(fixture).read_text()
# Node 1 is head, node 2 is tail: link, read the link, unlink; the receiver releases tail, then main releases head.
STEPS, ORDER = "1.0=2 r1.0 1.0=-", (2, 1)
FOLLOWED = STEPS + " r2.v"  # the receiver reads its node


def run(args):
    return subprocess.run(args, capture_output=True, text=True)


def compile_twice(root, name, text):
    path = root / (name + ".nl")
    path.write_text(text)
    emitted, retry = run([compiler, str(path)]), run([compiler, str(path)])
    assert emitted.returncode == retry.returncode == 0 and emitted.stdout == retry.stdout and not emitted.stderr, (
        name, emitted.stderr)
    return path, emitted.stdout


def checked_values(path):
    checked = run([probe, str(path)])
    assert checked.returncode == 0, checked.stderr
    rows = [(row.split()[0], list(map(int, row.split()[1:]))) for row in checked.stdout.splitlines()]
    initial, roots, fields, calls = ([v for k, v in rows if k == kind] for kind in ("INIT", "ROOT", "FIELD", "CALL"))
    assert len(initial) == 2 and len(fields) == 3 and len(calls) == 1
    function, pointer, allocation, domain, read = calls[0]
    assert len({pointer, allocation, domain}) == 3
    assert len(roots) == 4 + read and all(initial[0][i] != initial[1][i] for i in range(4))
    # Place, incarnation and Domain of each reference: head, head, tail, head, and tail again in the receiver.
    assert [row[2:5] for row in roots] == [initial[k][1:4] for k in (0, 0, 1, 0, 1)[:4 + read]]
    assert not read or roots[4][0] == pointer
    return [row[4] for row in initial]


def corruptions(code):
    """Each entry breaks one duty of the generated program; the last item is the request that fails."""
    # The releases in text order: tail in the receiver, head when tail fails, head at the end.
    call = r"^\s*nl_fn_\d+\((nl_\w+), (nl_\w+), nl_\w+\);"
    enter = r"^static void nl_fn_\d+\([^;()]+ nl_\w+\)\n\{"
    yield "wrong_callee_tail", change(code, TARGET, 0, instead(1)), None
    yield "wrong_call_tail", change(code, call, 0, instead(1)), None
    yield "forged_some", change(code, SOME, 0, instead(1)), None
    yield "missing_unlink", change(code, WRITE, 1, lambda m: f"(void){m[2]};"), None
    yield "cross_free", change(code, RELEASE, 0, lambda m: free(1)), None
    yield "donor_tail_free", change(code, call, 0, before(free(2))), None
    yield "double_free", change(code, RELEASE, 0, after(free(2))), None
    yield "premature_free", change(code, enter, 0, after(free(2))), None
    yield "second_null_leak", change(code, RELEASE, 1, lambda m: ""), 2
    yield "skipped_receiver_free", change(code, RELEASE, 0, lambda m: ""), None


read_loan = """    loan_read(tail_life) { |stable_t|
        let root_r = ref_from_ptr(read, tail_ptr, stable_t);
        unit
    };
"""
variants = {
    "primary":source,
    "renamed":source.replace("Node","Cell").replace("next","link").replace("payload","datum").replace("tail_ptr","p_arg").replace("tail_allocation","a_arg").replace("tail_life","d_arg").replace("receive_and_release_tail","release_cell"),
    "without_optional_read":source.replace(read_loan,""),
}
followed = source.replace(read_loan, """    let payload = loan_read(tail_life) { |stable_t|
        let root_r = ref_from_ptr(read, tail_ptr, stable_t);
        read(root_r@payload)
    };
    assert(payload == u8(2));
""")
assert followed != source
with tempfile.TemporaryDirectory(prefix="handoff-native-") as directory:
    root = pathlib.Path(directory)
    for name, text in variants.items():
        path, code = compile_twice(root, name, text)
        check(cc, sanitizer, root, name, code, checked_values(path), STEPS, ORDER)
    _, code = compile_twice(root, "followed", followed)
    check(cc, sanitizer, root, "followed", code, [1, 2], FOLLOWED, ORDER)
    mutants = list(corruptions(code))
    assert len(mutants) == 10
    for name, altered, fail in mutants:
        broken(cc, root, name, altered, [1, 2], FOLLOWED, ORDER, fail=fail)
print("live-tail native: 4 actual-source variants, 3 NULL/both outcomes traced/plain, 10 corruption controls noticed")
