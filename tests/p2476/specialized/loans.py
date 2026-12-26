"""loan_read_ptr on a struct (#2476): a pointer from ptr_from_ref lends the
local that it names, as a loan of that local would. The specialized route took
this only for a node, and only with a body that does not read it."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

compiler, host, sanitizer = sys.argv[1:]
TYPES = """struct Node { next: Option<ptr<Node>>, payload: u8 }
struct Pair { a: u8, b: usize }
fn payload(n: ref<read, Node>) -> u8 { read(n@payload) }
"""
TAIL = """let tail = Node { next: Option<ptr<Node>>::None, payload: u8(7) };
    let p = loan_read(tail) { |r| ptr_from_ref(r) };
    """


def main(body, tail=TAIL):
    return f"fn main() -> unit {{\n    {tail}{body}\n    unit\n}}\n"


def seven(value):
    return f"let x = {value}; assert(x == u8(7));"


READ = "loan_read_ptr(p) { |r| read(r@payload) }"
RUNS = {
    "read": main(seven(READ)),
    "read after a write": main("let old = loan_write(tail@payload) { |w| replace(w, u8(9)) };"
                               f" let x = {READ}; assert(x == u8(9)); assert(old == u8(7));"),
    "a second pointer": main("let q = loan_read_ptr(p) { |r| ptr_from_ref(r) }; "
                             + seven(READ.replace("(p)", "(q)"))),
    "a call in the loan": main(seven("loan_read_ptr(p) { |r| payload(r) }")),
    "a pointer from a link": main(
        "let head = Node { next: Option<ptr<Node>>::Some(p), payload: u8(1) }; let link = head@next;"
        f" match link {{ None => {{ unit }}, Some(q) => {{ {seven(READ.replace('(p)', '(q)'))} unit }}, }};"),
    "a struct without a link": main("let x = loan_read_ptr(p) { |r| read(r@b) }; assert(x == usize(300));",
                                    "let pair = Pair { a: u8(3), b: usize(300) };"
                                    " let p = loan_read(pair) { |r| ptr_from_ref(r) }; "),
    "an arm": f"fn get(c: bool) -> u8 {{ {TAIL} if (c) {{ {READ} }} else {{ u8(7) }} }}\n"
              + main("let x = get(true); let y = get(false); assert(x == u8(7)); assert(y == u8(7));", ""),
    "a node links to itself": main(
        "let old = loan_write(tail@next) { |w| replace(w, Option<ptr<Node>>::Some(p)) }; tail@next; "
        + seven(READ)),
    "a joined link is taken apart": f"fn get(c: bool) -> u8 {{ {TAIL} let none = Option<ptr<Node>>::None; "
        "let link = if (c) { Option<ptr<Node>>::Some(p) } else { none }; "
        f"let n = match link {{ None => {{ u8(6) }}, Some(q) => {{ q; u8(7) }}, }}; {seven(READ)} n }}\n"
        + main("let x = get(true); let y = get(false); assert(x == u8(7)); assert(y == u8(6));", ""),
    "a loop": main("loop (i = usize(0)) { if (i < usize(3)) { " + seven(READ)
                   + " continue(i + usize(1)); } else { break unit; } };"),
}
LINKS = (Path(__file__).resolve().parents[2] / "fixtures/heap_link_semantic.nl").read_text()
VARIANTS = {
    "a node from malloc links to a local": ("struct Node", "struct Unrelated { value: u8 }\nstruct Node"),
    "the link is read through a write ref": ("let root_r = ref_from_ptr(read,", "let root_r = ref_from_ptr(write,"),
    "the ref to the link has a name": ("replace(root_w@next,", "let link_ref = root_w@next; replace(link_ref,"),
}
STOPS = {
    "the reference leaves": ("P8-EXIT-DEPENDENCY", main("let r = loan_read_ptr(p) { |r| r };")),
    "the local has ended": ("P3-STALE-POINTER", main("loan_read_ptr(p) { |r| unit };", f"let p = {{ {TAIL} p }}; ")),
    "a write through a read loan": ("P3-TYPE-MISMATCH",
                                    main("loan_read_ptr(p) { |r| replace(r@payload, u8(1)); unit };")),
    "one of two locals": ("P3-UNKNOWN-PROVENANCE",
                          f"fn pick(c: bool) -> u8 {{ {TAIL} let other = Node {{ next: Option<ptr<Node>>::None,"
                          " payload: u8(8) }; let q = loan_read(other) { |r| ptr_from_ref(r) };"
                          f" let j = if (c) {{ p }} else {{ q }}; {READ.replace('(p)', '(j)')} }}\n"
                          + main("let x = pick(true);", "")),
    "a pointer from a caller": ("P3-UNKNOWN-PROVENANCE",
                                f"fn get(p: ptr<Node>) -> u8 {{ {READ} }}\n" + main("let x = get(p);")),
}


def call(*command):
    return subprocess.run([str(part) for part in command], capture_output=True, text=True, timeout=120)


with TemporaryDirectory(prefix="newlang-p2476-loans-") as directory:
    source, generated, binary = (Path(directory, name) for name in ("x.nl", "x.c", "x"))
    flags = ["-std=c17", "-O1", "-pedantic-errors", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    for name, program in RUNS.items():
        source.write_text(TYPES + program)
        for command in ((compiler, "--check", source), (compiler, "--emit-c17-to", generated, source),
                        (host, *flags, generated, "-o", binary), (binary,)):
            result = call(*command)
            assert result.returncode == 0 and not result.stdout and not result.stderr, (name, program, result)
        # The assertions are not idle: a wrong number stops the program.
        source.write_text(TYPES + program.replace("== u8(7)", "== u8(6)").replace("== u8(9)", "== u8(6)")
                          .replace("== usize(300)", "== usize(301)"))
        assert call(compiler, "--emit-c17-to", generated, source).returncode == 0, name
        assert call(host, *flags, generated, "-o", binary).returncode == 0, name
        assert "assertion failed" in call(binary).stderr, name
    for name, (before, after) in VARIANTS.items():
        source.write_text(LINKS.replace(before, after, 1))
        for command in ((compiler, "--emit-c17-to", generated, source),
                        (host, *flags, generated, "-o", binary), (binary,)):
            result = call(*command)
            assert result.returncode == 0 and not result.stdout and not result.stderr, (name, result)
        assert "Bounded Checked-C" not in generated.read_text(), name
    for name, (code, program) in STOPS.items():
        source.write_text(TYPES + program)
        result = call(compiler, "--check", source)
        assert result.returncode == 3 and f"[{code}]" in result.stderr.splitlines()[0], (name, code, result)
print(f"p2476: {len(RUNS) + len(VARIANTS)} loans through a pointer run, {len(STOPS)} are refused")
