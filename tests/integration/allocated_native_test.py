"""Checked-only data-flow evidence plus the memory trace of the native program (#2476)."""
import pathlib
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "p2476"))
from heap_trace import (CHOSEN, RELEASE, SOME, WRITE, after, before, broken, change, check, free,  # noqa: E402
                        instead)

compiler, probe, cc, fixture, sanitizer = sys.argv[1:]
actual = pathlib.Path(fixture).read_text()


def replace(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def run(args):
    return subprocess.run(args, capture_output=True, text=True)


def compile_twice(root, name, text):
    source = root / (name + ".nl")
    source.write_text(text)
    emitted, again = run([compiler, str(source)]), run([compiler, str(source)])
    assert emitted.returncode == 0 and emitted.stdout == again.stdout and not emitted.stderr, (name, emitted)
    return source, emitted.stdout


def corruptions(code):
    """Each entry breaks one duty of the generated program."""
    yield "missing_release", change(code, RELEASE, 0, lambda m: "")
    yield "extra_release", change(code, RELEASE, 0, after("free(NULL);"))
    yield "no_unlink", change(code, WRITE, 1, lambda m: f"(void){m[2]};")
    yield "no_link", change(code, WRITE, 0, lambda m: f"(void){m[2]};")
    yield "wrong_pointer", change(code, SOME, 0, instead(0))
    yield "wrong_payload", change(code, r"uint8_t (nl_\w+) ?= ?2;", 0, lambda m: m[0].replace("= 2", "= 3"))
    yield "release_before_end", change(code, CHOSEN, 0, after(free(1)))


# head is a local and tail is node 1. Reading the payload shows where the link of head leads, and the last
# assertion shows that head was unlinked before tail ended.
followed = replace(replace(replace(actual, """loan_read(life) { |stable|
                    let access = ref_from_ptr(read, q, stable);
                    unit
                }""", """let payload = loan_read(life) { |stable|
                    let access = ref_from_ptr(read, q, stable);
                    read(access@payload)
                };
                assert(payload == u8(2));
                unit"""), "None => { unit },\n            Some(q)", "None => { assert(false); unit },\n            Some(q)"),
                   "        let empty_again =",
                   "        match head@next { None => { unit }, Some(rest) => { assert(false); unit }, };\n"
                   "        let empty_again =")
arm = "            None => { unit },\n"
variants = {
    "primary": actual,
    "renamed": actual.replace("Node", "Cell").replace("next", "link").replace("payload", "datum"),
    "values": actual.replace("u8(1)", "u8(11)").replace("u8(2)", "u8(37)"),
    "direct_tail": replace(actual, "ref_from_ptr(read, q, stable)", "ref_from_ptr(read, tail, stable)"),
    "stability_alias": replace(actual, "let access = ref_from_ptr(read, q, stable);",
                               "let borrowed=stable; let access=ref_from_ptr(read,q,borrowed);"),
    # Finite copied-link match arm source order is immaterial to tag selection.
    "arm_order": replace(replace(actual, arm, ""), "        };\n\n        let old_some",
                         "            None => {unit},\n        };\n\n        let old_some"),
}
with tempfile.TemporaryDirectory(prefix="allocated-native-") as directory:
    root = pathlib.Path(directory)
    for name, text in variants.items():
        source, code = compile_twice(root, name, text)
        checked = run([probe, str(source)])
        assert checked.returncode == 0, checked.stderr
        head, tail, pointer, stable = map(int, checked.stdout.split())
        assert (head, tail) == ((11, 37) if name == "values" else (1, 2)) and pointer != stable
        check(cc, sanitizer, root, name, code, [tail], "", (1,))
    _, code = compile_twice(root, "followed", followed)
    check(cc, sanitizer, root, "followed", code, [2], "r1.v", (1,))
    mutants = list(corruptions(code))
    assert len(mutants) == 7
    for name, altered in mutants:
        broken(cc, root, name, altered, [2], "r1.v", (1,))
print("allocated native lifecycle: real success/None, memory trace, followed link and 7 corruption controls passed")
