"""--contracts=assume on a program that allocates (#2476). Without an assertion
the two contract modes are the same program, so they emit the same C17. One
assertion anywhere in the unit keeps the refusal, whether or not it runs."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

compiler = sys.argv[1]
NODE = "struct Node { next: Option<ptr<Node>>, payload: u8 }\n"
CHECK = "assert(n < usize(9));"


def program(helper="", before="", loan="", arm="", rest="", unused=""):
    return NODE + f"""fn help(n: usize) -> unit {{ {helper} unit }}
fn unused(n: usize) -> unit {{ {unused} unit }}
fn work(n: usize) -> unit {{
    {before}
    match try_allocate_one<Node>() {{ None => {{ unit }}, Some(bundle) => {{
        {arm}
        let OneBacking {{ allocation, raw }} = bundle;
        let s = into_slot<Node>(raw); let life = lifetime_domain();
        let p = loan_read(life) {{ |x|
            initialize(s, Node {{ next: Option<ptr<Node>>::None, payload: u8(7) }}, x) }};
        let got = loan_read(life) {{ |x| {loan} let r = ref_from_ptr(read, p, x); read(r@payload) }};
        {rest}
        let e = loan_exclusive_read(life) {{ |x| destroy(p, x) }};
        let f = erase_slot<Node>(e); finalize_domain(life); deallocate(allocation, f);
        unit }} }}
}}
fn main() -> unit {{ help(usize(1)); work(usize(1)); unit }}
"""


BYTE = """fn main() -> unit { match try_allocate_one<u8>() { None => { unit }, Some(g) => {
    let OneBacking { allocation, raw } = g; deallocate(allocation, raw); unit } } }
"""
LOOP = "loop (i = usize(0)) { if (i < n) { %s continue(i + usize(1)); } else { break unit; } };"
HERE = Path(__file__).resolve().parent
SAME = {
    "a node": program(),
    "a loop": program(rest=LOOP % ""),
    "the name in a comment": program(rest="// assert(false);\n"),
    "an unchecked reference": program(
        rest="let z = loan_read(life) { |x| let r = unchecked ref_from_ptr(read, p, x); read(r@payload) };"),
    "a byte": BYTE,
}
SAME |= {path.name: path.read_text() for path in (
    HERE / "two_releases.nl", HERE.parent / "p1507/A-direct-zero.nl",
    HERE.parent / "p1539/P-nonzero.nl", HERE.parent / "p2356/counter.nl")}
KEPT = {
    "in a function that is called": program(helper=CHECK),
    "in a function that nothing calls": program(unused=CHECK),
    "before the allocation": program(before=CHECK),
    "in the arm": program(arm=CHECK),
    "in a loan": program(loan=CHECK),
    "after the node": program(rest="assert(got == u8(7));"),
    "in a loop": program(rest=LOOP % CHECK),
    "in an arm of an if": program(rest=f"if (n < usize(2)) {{ {CHECK} unit }} else {{ unit }};"),
    "after an unchecked reference": program(
        rest="let z = loan_read(life) { |x| let r = unchecked ref_from_ptr(read, p, x); read(r@payload) };"
             + CHECK),
    "a byte, in a function that nothing calls": f"fn unused(n: usize) -> unit {{ {CHECK} unit }}\n" + BYTE,
}

with TemporaryDirectory() as directory:
    source = Path(directory) / "case.nl"

    def emit(text, *flags):
        source.write_text(text)
        return subprocess.run([compiler, *flags, source], capture_output=True)

    for name, text in SAME.items():
        default, assumed = emit(text), emit(text, "--contracts=assume")
        assert default.returncode == 0 and default.stdout, (name, default.stderr)
        assert (assumed.returncode, assumed.stdout, assumed.stderr) == (0, default.stdout, b""), (name, assumed.stderr)
    for name, text in KEPT.items():
        default, assumed = emit(text), emit(text, "--contracts=assume")
        assert default.returncode == 0 and default.stdout, (name, default.stderr)
        assert assumed.returncode == 4 and not assumed.stdout, (name, assumed)
        assert b"V1-BACKEND-UNSUPPORTED" in assumed.stderr, (name, assumed.stderr)
print(f"{len(SAME)} the same, {len(KEPT)} refused")
