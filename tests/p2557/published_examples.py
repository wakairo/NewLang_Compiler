"""Check, emit and run complete examples from the normative specification."""

import re
import subprocess
import sys
import tempfile
from pathlib import Path

GROW_MAIN = """\
fn main() -> unit {
    match try_heap_array<u8>(usize(1)) {
        None => { assert(false) },
        Some(b) => {
            let t = new_text(b);
            let saved = loan_write(t) { |w| push(w, u8(65)) };
            assert(saved);
            let grew = loan_write(t) { |w| grow(w, usize(2)) };
            if (grew) {
                let saved_next = loan_write(t) { |w| push(w, u8(66)) };
                assert(saved_next);
                loan_write(t) { |w|
                    let s = array_span(w@data);
                    assert(usize(1) < len(s));
                    let first = read(element(s, usize(0)));
                    let second = read(element(s, usize(1)));
                    assert(first == u8(65) && second == u8(66))
                }
            } else { unit };
            end_text(t);
            assert(grew)
        },
    }
}
"""


def main(compiler, cc, specification):
    markdown = Path(specification).read_text(encoding="utf-8")
    blocks = re.findall(r"^```newlang\n(.*?)^```$", markdown, re.MULTILINE | re.DOTALL)

    def example(first_line):
        candidates = [block for block in blocks if block.startswith(first_line)]
        if len(candidates) != 1:
            raise ValueError(f"Expected one published example starting with {first_line!r}")
        return candidates[0]

    counter = example("struct Counter { amount: u8 }")  # §3.2a
    text = example("struct Text { data: HeapArray<u8>, used: usize }")  # §3.2c
    grow = example("fn grow(t: ref<write,Text>, n: usize) -> bool {")  # §3.2c
    take_down = example("fn take_down(slot: ref<write,Option<u8>>) -> u8 {")  # §26.14a
    # Keep Text's declaration and helpers. The separate grow excerpt has no main.
    text_helpers, _main, _body = text.partition("\nfn main() -> unit {")
    if not _main:
        raise ValueError("The published Text example must include its main")
    examples = {
        "counter": counter,
        "text": text,
        "grow": text_helpers + "\n\n" + grow + "\n" + GROW_MAIN,
        "take_down": take_down,
    }

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        for name, source in examples.items():
            print(name, flush=True)
            pank = work / f"{name}.pank"
            c17 = work / f"{name}.c"
            pank.write_text(source, encoding="utf-8")
            subprocess.run((compiler, "--check", pank), check=True, timeout=30)
            subprocess.run((compiler, "--emit-c17-to", c17, pank), check=True, timeout=30)
            for optimization in ("-O0", "-O2"):
                executable = work / f"{name}{optimization}"
                subprocess.run((cc, "-std=c17", "-pedantic-errors", optimization,
                                c17, "-o", executable), check=True, timeout=30)
                subprocess.run((executable,), check=True, timeout=10)


if __name__ == "__main__":
    main(*sys.argv[1:])
