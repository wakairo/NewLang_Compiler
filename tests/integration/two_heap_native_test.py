"""Full actual source, independent checked expectations, and the memory trace of the native program (#2476).
No source-value extraction, seeded topology or expected C substituted as output.
"""
import pathlib
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "p2476"))
from heap_trace import (CHOSEN, END, FIELD, RELEASE, SOME, TARGET, WRITE, after, before, broken,  # noqa: E402
                        change, check, free, instead)

compiler, probe, cc, fixture, sanitizer = sys.argv[1:]
source = pathlib.Path(fixture).read_text()
# Node 1 is head, node 2 is tail: link head to tail, read the link, unlink, release tail and then head.
STEPS, ORDER = "1.0=2 r1.0 1.0=-", (2, 1)


def run(args):
    return subprocess.run(args, capture_output=True, text=True)


def compile_twice(path):
    emitted, retry = run([compiler, str(path)]), run([compiler, str(path)])
    assert emitted.returncode == retry.returncode == 0 and emitted.stdout == retry.stdout and not emitted.stderr
    return emitted.stdout


def emit(root, name, text):
    path = root / (name + ".nl")
    path.write_text(text)
    checked = run([probe, str(path)])
    assert checked.returncode == 0, checked.stderr
    records = [(row.split()[0], list(map(int, row.split()[1:]))) for row in checked.stdout.splitlines()]
    initial = [v for k, v in records if k == "INIT"]
    roots = [v for k, v in records if k == "ROOT"]
    fields = [v for k, v in records if k == "FIELD"]
    assert len(initial) == 2 and len(roots) == 4 and len(fields) == 3
    assert all(initial[0][i] != initial[1][i] for i in range(4))
    # Place, incarnation and Domain of the references to head, head, tail and head, then their access.
    assert [row[2:5] for row in roots] == [initial[k][1:4] for k in (0, 0, 1, 0)]
    assert [row[6] for row in roots] == [1, 0, 0, 1]
    return compile_twice(path), [row[4] for row in initial]


def corruptions(code):
    """Each entry breaks one duty of the generated program; the last item is the request that fails."""
    release = [lambda new, k=k: change(code, RELEASE, k, new) for k in range(3)]  # head after a failure, tail, head
    yield "wrong_tail", change(code, SOME, 0, instead(1)), None
    yield "wrong_head", change(code, FIELD, 0, instead(2)), None
    yield "unrelated_node", change(code, FIELD, 0, instead(0)), None
    yield "wrong_field", change(code, FIELD, 0, lambda m: f"= (__typeof__(&{m[1]}->f0))&{m[1]}->f1;"), None
    yield "forced_tag", change(code, WRITE, 0, after(" *(unsigned char *)trace_block(1) -= 1;")), None
    yield "wrong_payload", change(code, WRITE, 0, after(" ((unsigned char *)trace_block(1))[16] = 9;")), None
    yield "missing_write", change(code, WRITE, 0, lambda m: f"(void){m[2]};"), None
    yield "missing_unlink", change(code, WRITE, 1, lambda m: f"(void){m[2]};"), None
    yield "cross_free", release[1](lambda m: free(1)), None
    yield "interior_free", release[1](lambda m: "free((char *)trace_block(2) + 1);"), None
    yield "swapped_release", change(release[1](lambda m: free(1)), RELEASE, 1, lambda m: free(2)), None
    yield "double_free", release[2](after(" free(NULL);")), None
    yield "free_early", release[0](before(free(1))), 2
    yield "second_null_head_leak", release[0](lambda m: ""), 2
    yield "hidden_cleanup", change(code, END, 0, before("free(NULL);")), 1


none_start = source.index("                None =>")
some_start = source.index("                Some(tail_bundle)", none_start)
inner_end = source.index("            }\n        },", some_start)
reversed_arms = source[:none_start] + source[some_start:inner_end] + source[none_start:some_start] + source[inner_end:]
variants = {
    "canonical": source,
    "renamed": source.replace("Node", "Cell").replace("next", "link").replace("payload", "datum"),
    "values": source.replace("u8(1)", "u8(11)").replace("u8(2)", "u8(37)"),
    "aliases": source.replace("let head_w = ref_from_ptr(write, ptr_h, stable_h);", "let p=ptr_h;let s=stable_h;let head_w=ref_from_ptr(write,p,s);").replace("head_w@next", "alias@next").replace("replace(alias@next", "let alias=head_w;replace(alias@next"),
    "owner_alias": source.replace("let allocation_h = allocation;", "let owned=allocation;let allocation_h=owned;"),
    "tail_operands": source.replace("let tail_r = ref_from_ptr(read, q, stable_t);", "let p=q;let s=stable_t;let tail_r=ref_from_ptr(read,p,s);"),
    "reverse_inner": reversed_arms,
}
# The copied link names tail: its payload is read through the copy.
followed = source.replace("""loan_read(life_t) { |stable_t|
                                let tail_r = ref_from_ptr(read, q, stable_t);
                                unit
                            }""", """let payload = loan_read(life_t) { |stable_t|
                                let tail_r = ref_from_ptr(read, q, stable_t);
                                read(tail_r@payload)
                            };
                            assert(payload == u8(2));
                            unit""")
assert followed != source
with tempfile.TemporaryDirectory(prefix="two-heap-native-") as directory:
    root = pathlib.Path(directory)
    for name, text in variants.items():
        code, values = emit(root, name, text)
        check(cc, sanitizer, root, name, code, values, STEPS, ORDER)
        if name == "canonical":
            count = 0
            for reason, altered, fail in corruptions(code):
                broken(cc, root, reason, altered, values, STEPS, ORDER, fail=fail)
                count += 1
    steps = STEPS.replace("r1.0", "r1.0 r2.v")
    (root / "followed.nl").write_text(followed)
    code, values = compile_twice(root / "followed.nl"), [1, 2]
    check(cc, sanitizer, root, "followed", code, values, steps, ORDER)
    for reason, pattern, number in (("forced_copy", CHOSEN, 0), ("wrong_reloan", TARGET, 2)):
        broken(cc, root, reason, change(code, pattern, number, instead(1)), values, steps, ORDER)
        count += 1
assert count == 17
print("two-heap native: 8 source variants, 3 outcomes traced and plain, 17 generated-C corruption controls noticed")
