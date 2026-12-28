"""`unchecked ref_from_ptr` on the ordinary emitter (#2476). The author vouches
that a pointer from an if or a match leads to a live root of the Domain that is
lent (section 8.2). The candidates that do not are left out; when none is left,
the condition is known to be false and the program is refused.
"""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[3]
compiler, host, sanitizer = sys.argv[1:]
# The specialized route takes no unit with another struct.
TYPES = """struct Unrelated { value: u8 }
struct Node { next: Option<ptr<Node>>, payload: u8 }
"""


def node(name, value, rest, held=""):
    """A node in `rest`; `held` ends the nodes around it if the request fails."""
    return f"""match try_allocate_one<Node>() {{
    None => {{ {held} unit }},
    Some(bundle) => {{
        let OneBacking {{ allocation: {name}_owner, raw: {name}_raw }} = bundle;
        let {name}_slot = into_slot<Node>({name}_raw);
        let {name}_life = lifetime_domain();
        let {name} = loan_read({name}_life) {{ |s|
            initialize({name}_slot, Node {{ next: Option<ptr<Node>>::None, payload: u8({value}) }}, s)
        }};
        {rest}
        unit
    }},
}}"""


def end(name):
    return (f"let {name}_empty = loan_exclusive_read({name}_life) {{ |e| destroy({name}, e) }}; "
            f"let {name}_full = erase_slot<Node>({name}_empty); finalize_domain({name}_life); "
            f"deallocate({name}_owner, {name}_full); ")


def two(body, ends=None):
    """`body` with two nodes, a (7) and b (9), and a number n that is 1."""
    ends = end("b") + end("a") if ends is None else ends
    return (TYPES + "fn work(n: usize) -> unit {\n" + node("a", 7, node("b", 9, body + ends, end("a")) + ";")
            + "\n}\nfn main() -> unit { work(usize(1)); unit }\n")


PICK = "let p = if (n < usize(2)) { a } else { b }; "


def lend(life, body, pointer="p", access="read", word="unchecked "):
    return f"loan_read({life}_life) {{ |s| let r = {word}ref_from_ptr({access}, {pointer}, s); {body} }}"


READ = "let x = " + lend("a", "read(r@payload)") + "; assert(x == u8(7)); "
RUNS = {
    "an if": two(PICK + READ),
    "a copy of the pointer": two(PICK + "let q = p; " + READ.replace(", p,", ", q,")),
    "a match over a link": two(
        "if (n < usize(2)) { let old = " + lend("b", "replace(r@next, Option<ptr<Node>>::Some(a))", "b", "write", "")
        + "; unit } else { unit }; "
        "let link = " + lend("b", "read(r@next)", "b", word="") + "; "
        "let p = match link { None => { b }, Some(q) => { q }, }; " + READ),
    "a call takes the ref": two(PICK + READ.replace("read(r@payload)", "payload(r)"))
        + "fn payload(n: ref<read, Node>) -> u8 { read(n@payload) }\n",
    "the whole node": two(PICK + READ.replace("read(r@payload)", "let whole = read(r); whole@payload")),
    "the other candidate has ended": two(PICK + end("b") + READ, end("a")),
    "a write to the other candidate during the loan": two(
        PICK + READ.replace("read(r@payload)", "let old = " + lend("b", "replace(r2@payload, u8(1))", "b", "write", "")
                            .replace("let r =", "let r2 =").replace("|s|", "|s2|").replace(", s)", ", s2)")
                            + "; assert(old == u8(9)); read(r@payload)")),
    "an if writes a struct in the same function": two(
        "let pair = Node { next: Option<ptr<Node>>::None, payload: u8(1) }; "
        "let was = if (n < usize(2)) { loan_write(pair@payload) { |w| replace(w, u8(2)) } }"
        " else { loan_write(pair@payload) { |w| replace(w, u8(3)) } }; assert(was == u8(1)); " + PICK + READ),
    "the only candidate, which the compiler proves": two(
        READ.replace(", p,", ", a,")),
    "two reads, in two functions": two(PICK + READ).replace(
        "fn main()", two(PICK + READ).split("fn main()")[0].split(TYPES)[1].replace("work", "again")
        + "fn main()").replace("work(usize(1));", "work(usize(1)); again(usize(0));"),
}
STOPS = {
    "without unchecked": ("ALLOCATED-DOMAIN-MISMATCH", two(PICK + READ.replace("unchecked ", ""))),
    "no candidate is in the domain": ("ALLOCATED-DOMAIN-MISMATCH", two(
        "let other = lifetime_domain(); " + PICK + READ.replace("a_life", "other") + "finalize_domain(other); ")),
    "the known target is in another domain": ("ALLOCATED-DOMAIN-MISMATCH", two(READ.replace(", p,", ", b,"))),
    "both candidates have ended": ("ALLOCATED-DOMAIN-MISMATCH", two(
        "let other = lifetime_domain(); " + PICK + end("b") + end("a") + READ.replace("a_life", "other")
        + "finalize_domain(other); ", "")),
    "a write": ("UNCHECKED-READ-MODE", two(PICK + "let x = " + lend("a", "replace(r@payload, u8(1))", access="write") + "; ")),
    "a write through the ref": ("P3-TYPE-MISMATCH", two(PICK + "let x = " + lend("a", "replace(r@payload, u8(1))") + "; ")),
    "the ref leaves the loan": ("P8-EXIT-DEPENDENCY", two(PICK + "let r = " + lend("a", "r") + "; ")),
    "the ref becomes a pointer": ("UNCHECKED-REF-USE", two(
        PICK + "let q = " + lend("a", "ptr_from_ref(r)") + "; let a = q; ")),
    "the ref becomes a pointer in a call": ("UNCHECKED-REF-USE", two(PICK + "let q = " + lend("a", "pointer(r)") + "; ")
        + "fn pointer(n: ref<read, Node>) -> ptr<Node> { ptr_from_ref(n) }\n"),
    "a link that the ref reads": ("P3-UNKNOWN-PROVENANCE", two(
        "let old = " + lend("b", "replace(r@next, Option<ptr<Node>>::Some(a))", "b", "write", "")
        + "; let p = if (n < usize(2)) { b } else { a }; let l = " + lend("b", "read(r@next)")
        + "; match l { None => { unit }, Some(q) => { let x = " + lend("a", "read(r@payload)", "q", word="") + "; unit }, }; ")),
    "the root ends during the loan": ("P3-REF-CONFLICT", two(
        PICK + "let x = " + lend("a", "let gone = loan_exclusive_read(a_life) { |e| destroy(a, e) }; read(r@payload)")
        + "; ")),
    "the owner is not released": ("P6-AVAILABILITY-JOIN", two(PICK + READ, end("b"))),
    # The function may promise it for its parameter. This call breaks the promise.
    "a pointer that the domain does not hold": ("ALLOCATED-DOMAIN-MISMATCH", two(
        "let x = " + lend("a", "read(r@payload)", "q") + "; ").replace("n: usize", "n: usize, q: ptr<Node>")
        .replace("work(usize(1));", "let own = Node { payload: u8(1), next: Option<ptr<Node>>::None }; "
                 "let q = loan_read(own) { |r| ptr_from_ref(r) }; work(usize(1), q);")),
}
# The promise permits the operation. What the ref reads stays unknown to every
# proof outside `unchecked` (spec 8.2), so the program checks it by itself.
KNOWS = "let k = match l { None => { u8(1) }, Some(q) => { u8(0) }, }; "
READS = {
    "a field": (READ.split("assert")[0], "x"),
    "the whole node": (RUNS["the whole node"].split(PICK)[1].split("assert")[0], "x"),
    "a copy of the ref": ("let x = " + lend("a", "let q = r; read(q@payload)") + "; ", "x"),
    "a ref to the field": ("let x = " + lend("a", "let q = r@payload; read(q)") + "; ", "x"),
    "a call": ("let x = " + lend("a", "payload(r)") + "; ", "x"),
    "a call with the field": ("let x = " + lend("a", "value(r@payload)") + "; ", "x"),
    "a loop": ("let x = loop (i = usize(0)) { if (i < usize(3)) { let v = " + lend("a", "read(r@payload)")
               + "; break v; } else { break u8(1); } }; ", "x"),
    "a link": ("let l = " + lend("a", "read(r@next)") + "; " + KNOWS, "k"),
}
HELPERS = ("fn payload(n: ref<read, Node>) -> u8 { read(n@payload) }\n"
           "fn value(n: ref<read, u8>) -> u8 { read(n) }\n")
for name, (text, x) in READS.items():
    divide = f"let d = u8(14) / {x}; "
    STOPS["divides by " + name] = ("INTEGER-ARITHMETIC-PRECISION", two(PICK + text + divide) + HELPERS)
    RUNS["checks " + name] = two(PICK + text + f"assert({x} != u8(0)); {divide}assert({x} == u8({7 if x == 'x' else 1})); ") + HELPERS
    # The compiler proves this pointer itself, so it knows the value.
    RUNS["divides by " + name + ", proved"] = two(
        text.replace(", p, s", ", a, s") + divide + f"assert({x} == u8({7 if x == 'x' else 1})); ") + HELPERS


def three(body):
    """`body` with a (7) and c (3) in one Domain, and b (0) in another."""
    c_ends = end("c").replace("finalize_domain(c_life); ", "")
    c = node("c", 3, node("b", 0, body + end("b") + c_ends + end("a"), c_ends + end("a")) + ";", end("a"))
    return (TYPES + "fn work(n: usize) -> unit {\n"
            + node("a", 7, c.replace("let c_life = lifetime_domain();", "").replace("c_life", "a_life") + ";")
            + "\n}\nfn main() -> unit { work(usize(1)); unit }\n")


# A checked ref with the same targets, in the same loan, does not turn the
# promise into a proof. Nor does the promise weaken what the checked ref proves.
BESIDE = ("let p = if (n < usize(2)) { a } else { c }; let q = if (n < usize(3)) { p } else { b }; let x = "
          + lend("a", "read(r@payload)", "q").replace(
              "|s|", "|s| let known = ref_from_ptr(read, p, s); let y = read(known@payload); ") + "; ")
STOPS["divides by a field, beside a checked ref"] = (
    "INTEGER-ARITHMETIC-PRECISION", three(BESIDE + "let d = u8(14) / x; "))
RUNS["checks a field, beside a checked ref"] = three(
    BESIDE.replace("payload); ", "payload); let e = u8(14) / y; ", 1)
    + "assert(x != u8(0)); let d = u8(14) / x; assert(x == u8(7)); ")
ORIGINALS = [ROOT / "tests/p1420/U.nl", ROOT / "tests/p1420/Alias.nl", ROOT / "tests/p1426/False.nl"]


def call(*command):
    return subprocess.run([str(part) for part in command], capture_output=True, text=True, timeout=120)


def run(source, wanted):
    generated, binary = source.with_suffix(".c"), source.with_suffix("")
    flags = ["-std=c17", "-O1", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-Wno-tautological-compare"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    for command in ((compiler, "--check", source), (compiler, "--emit-c17-to", generated, source),
                    (host, *flags, generated, "-o", binary)):
        result = call(*command)
        assert result.returncode == 0 and not result.stdout and not result.stderr, (source.name, result)
    result = call(binary)
    assert wanted in result.stderr if wanted else result.returncode == 0 and not result.stderr, (source.name, result)


with TemporaryDirectory(prefix="newlang-p2476-unchecked-") as directory:
    source = Path(directory, "x.nl")
    for name, program in RUNS.items():
        source.write_text(program)
        run(source, "")
        # The generated C marks what the compiler has not proved itself.
        marks = source.with_suffix(".c").read_text().count("/* unchecked:")
        assert marks == (0 if "prove" in name else program.count("unchecked")), (name, marks)
        wrong = program.replace("== u8(7)", "== u8(6)") if "== u8(7)" in program else program.replace("== u8(1)", "== u8(2)")
        source.write_text(wrong)
        run(source, "assertion failed")
    for original in ORIGINALS:
        source.write_text(TYPES.splitlines()[0] + "\n" + original.read_text())
        run(source, "")
    for name, (code, program) in STOPS.items():
        source.write_text(program)
        result = call(compiler, "--check", source)
        assert result.returncode in (3, 4) and f"[{code}]" in result.stderr.splitlines()[0], (name, code, result)
print(f"p2476: {len(RUNS) + len(ORIGINALS)} programs with unchecked ref_from_ptr run, {len(STOPS)} are refused")
