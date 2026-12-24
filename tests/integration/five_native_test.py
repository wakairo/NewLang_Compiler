"""Real production source to C17 to native, independent checked IDs and the memory trace of the program (#2476).
Guest NULL injection is separate from compiler OOM. Released memory is kept, so a broken program is noticed by its
trace instead of by undefined behavior.
"""
import hashlib
import pathlib
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "p2476"))
from five_roots import LINKS, ORDER, checked_values, rows_of  # noqa: E402
from heap_trace import (END, FIELD, RELEASE, REQUEST, WRITE, after, before, broken, change, check, free,  # noqa: E402
                        instead)

compiler, probe, cc, fixture, sanitizer = sys.argv[1:]
source = pathlib.Path(fixture).read_text()
assert hashlib.sha256(source.encode()).hexdigest() == "812042833072145f761ddc21cbf774d81b64da3a34f6d466ba7db01a6d704d7d"


def run(args):
    return subprocess.run(args, capture_output=True, text=True)


def block_end(text, start):
    depth = 0
    for i in range(start, len(text)):
        depth += (text[i] == "{") - (text[i] == "}")
        if depth == 0:
            return i
    raise AssertionError("unclosed block")

def swap(text, site):
    start = -1
    for _ in range(site):
        start = text.index("match try_allocate_one<Node>()", start + 1)
    a = text.index("None =>", start)
    ae = text.index("\n", block_end(text, text.index("{", a))) + 1
    b = text.index("Some(bundle_", ae)
    be = text.index("\n", block_end(text, text.index("{", b))) + 1
    a = text.rfind("\n", 0, a) + 1
    b = text.rfind("\n", 0, b) + 1
    return text[:a] + text[b:be] + text[a:ae] + text[be:]

def prepare(root, name, text):
    path = root / (name + ".nl")
    path.write_text(text)
    checked = run([probe, str(path)])
    assert checked.returncode == 0, (name, checked.stderr)
    values = checked_values(rows_of(checked.stdout), LINKS)
    emitted, retry = run([compiler, str(path)]), run([compiler, str(path)])
    assert emitted.returncode == retry.returncode == 0 and emitted.stdout == retry.stdout and not emitted.stderr, (
        name, emitted.stderr)
    return emitted.stdout, values


def corruptions(code):
    """Each entry breaks one duty of the generated program; the last item is the request that fails."""
    # The releases in text order: src when A fails, then A and src when B fails, and so on.
    yield "wrong_field", change(code, FIELD, 0, lambda m: f"= &{m[1]}->f0;"), None
    yield "wrong_node", change(code, FIELD, 0, instead(2)), None
    yield "missing_write", change(code, WRITE, 0, lambda m: f"(void){m[2]};"), None
    yield "wrong_tag", change(code, WRITE, 0, after(" ((unsigned char *)trace_block(1))[32] -= 1;")), None
    yield "wrong_owner", change(code, RELEASE, 1, lambda m: free(1)), 3
    yield "duplicate_free", change(code, RELEASE, 0, after(free(1))), 2
    yield "read_after_free", change(code, RELEASE, 0, after("(void)*(volatile unsigned char *)trace_block(1);")), 2
    yield "missing_free", change(code, RELEASE, 0, lambda m: ""), 2
    yield "early_free", change(code, WRITE, 0, before(free(5))), None
    yield "reused_node", change(code, REQUEST, 4, lambda m: "(void *)trace_block(4)"), None
    yield "hidden_cleanup", change(code, END, 0, before("free(NULL);")), 1


canonical = (pathlib.Path(__file__).with_name("spec_snapshots") / "five_root_positive.nl").read_text(encoding="utf-8")


def construction_permutation(text, order):
    pattern=r"( +)(next: Option<ptr<Node>>::None,)\n\1(prev: Option<ptr<Node>>::None,)\n\1(child: Option<ptr<Node>>::None,)"
    changed,count=re.subn(pattern,lambda m:"\n".join(m[1]+m[i+2] for i in order),text)
    assert count==5
    return changed


variants={"canonical":source,
          "alpha_inner_permutation":construction_permutation(swap(source,3),(1,0,2)).replace("Node","Cell").replace("ptr_","pointer_").replace("life_","domain_"),
          "outer_permutation":construction_permutation(swap(swap(source,1),5),(2,0,1)),
          "canonical_comments":canonical}
with tempfile.TemporaryDirectory(prefix="five-native-") as directory:
    root = pathlib.Path(directory)
    codes = {}
    for name, text in variants.items():
        codes[name], values = prepare(root, name, text)
        check(cc, sanitizer, root, name, codes[name], values, LINKS, ORDER, links=3)
    assert codes["canonical"] != codes["alpha_inner_permutation"] and codes["canonical"] != codes["outer_permutation"]
    mutants = list(corruptions(codes["canonical"]))
    assert len(mutants) == 11
    for name, altered, fail in mutants:
        broken(cc, root, name, altered, values, LINKS, ORDER, links=3, fail=fail)
    # This source is valid, but it does not build the topology of the library.
    changed = root / "changed_tail.nl"
    changed.write_text(source.replace("Some(ptr_C))", "Some(ptr_B))", 1))
    altered = run([compiler, str(changed)])
    assert altered.returncode == 0 and altered.stdout != codes["canonical"]
    broken(cc, root, "changed_tail", altered.stdout, values, LINKS, ORDER, links=3)
print("five-root native: four real-source variants, six worlds traced and plain, 11 C mutants and one changed topology")
