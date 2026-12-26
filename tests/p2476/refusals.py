"""The exit status names who refused a program with links: CHECK with 3, code generation alone with 4 (#2476).
The compiler reads such a program twice, and only one of the readings may accept it."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

LINKED = """struct Link { next: Option<ptr<Link>>, payload: u8, }
fn links() -> unit {
    let tail = Link { next: Option<ptr<Link>>::None, payload: u8(2) };
    let p = loan_read(tail) { |r| ptr_from_ref(r) };
    let head = Link { next: Option<ptr<Link>>::None, payload: u8(1) };
    %s
    unit
}
"""
# The bounded reading of Link refuses the first two; the ordinary reading accepts all three.
BODIES = ("head@payload;", "loan_write(head) { |w| unit };", "head@next;")
ACCEPTED = "fn main() -> unit { links(); unit }"
UNSUPPORTED = {
    "result": ("fn main() -> u8 { links(); u8(0) }", "V1-BACKEND-UNSUPPORTED"),
    "wide result": ("fn main() -> usize { links(); usize(0) }", "V1-BACKEND-UNSUPPORTED"),
}
REFUSED = {
    "type": ("fn main() -> unit { links(); let x: u8 = true; unit }", None),
    "unknown field": ("fn main() -> unit { links(); let c = Link { next: Option<ptr<Link>>::None, payload: u8(3) };"
                      " c@absent; unit }", "FIELD-UNKNOWN-FIELD"),
}


def main():
    compiler, count = sys.argv[1], 0
    with TemporaryDirectory(prefix="refusals-") as temp:
        path = Path(temp) / "program.nl"

        def run(*flags):
            return subprocess.run([compiler, *flags, str(path)], capture_output=True, text=True)

        def expect(name, text, checked, generated, code):
            nonlocal count
            path.write_text(text)
            check, result = run("--check"), run()
            assert check.returncode == checked and not check.stdout, (name, check)
            assert result.returncode == generated and bool(result.stdout) == (generated == 0), (name, result)
            assert (code is None or code in result.stderr) and bool(result.stderr) == (generated != 0), (name, result)
            assert not checked or check.stderr == result.stderr, (name, check, result)
            count += 1

        for body in BODIES:
            linked = LINKED % body
            expect(body, linked + ACCEPTED, 0, 0, None)
            for name, (entry, code) in UNSUPPORTED.items():
                expect((body, name), linked + entry, 0, 4, code)
            for name, (entry, code) in REFUSED.items():
                expect((body, name), linked + entry, 3, 3, code)
    assert count == 15
    print(f"refusals: {count} programs report who refused them")


if __name__ == "__main__":
    main()
