"""Check, emit and run complete examples from the normative specification."""

import re
import signal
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

APPEND_MAIN = """\
fn main() -> unit {
    let source = Array<u8,2>{u8(7), u8(8)};
    let target = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};
    loan_read(source) { |r|
        loan_write(target) { |w|
            let from = array_span(r);
            let to = array_span(w);
            let fits = append_at(to, usize(2), from);
            let too_far = append_at(to, usize(3), from);
            assert(fits && !too_far);
            let last = read(element(to, usize(3)));
            assert(last == u8(8))
        }
    }
}
"""

FIND_MAIN = """\
fn main() -> unit {
    let bytes = Array<u8,2>{u8(3), u8(8)};
    let missing = find_or(Option<span<read,u8>>::None, u8(8), true);
    assert(missing);
    loan_read(bytes) { |r|
        let text = array_span(r);
        let found = find_or(Option<span<read,u8>>::Some(text), u8(8), false);
        let empty = subspan(text, usize(0), usize(0));
        let absent = find_or(Option<span<read,u8>>::Some(empty), u8(8), true);
        assert(found && !absent)
    }
}
"""

READING_MAIN = """\
fn main() -> unit {
    let ready = process(sample(u8(2)));
    let cached = process(Reading::Cached(Sample { count: u8(7) }));
    let empty = process(Reading::Empty);
    assert(ready == u8(2) && cached == u8(7) && empty == u8(0))
}
"""

SEND_MAIN = """\
fn finish(ready: bool) -> unit {
    match try_heap_array<u8>(usize(3)) {
        None => { assert(false) },
        Some(data) => {
            let done = send_or_drop(data, ready);
            if (ready) { assert(done) } else { assert(!done) }
        },
    }
}

fn main() -> unit {
    finish(true);
    finish(false)
}
"""

EXPORT_DRIVER = """\
#include "example.h"
#include <assert.h>

int main(int argc, char **argv)
{
    size_t position = 0;
    unsigned char text[] = {3, 8};
    if (argc > 1) {
        (void)argv;
        return cfg_find(NULL, 0, 8, &position);
    }
    assert(cfg_value_kind(NULL) == 0 && cfg_value_kind("") == 1);
    assert(cfg_value_kind("pank") == 2);
    assert(cfg_find(text, sizeof text, 8, &position) && position == 1);
    assert(!cfg_find(text, sizeof text, 7, &position) && position == 0);
}
"""

EXTERN_HEADER = """\
#include <stddef.h>
#include <stdint.h>
struct list { size_t used; };
int32_t list_put(struct list *l, const uint8_t *text, size_t text_len);
"""

EXTERN_DRIVER = """\
#include "example.h"
#include "product.h"
#include <assert.h>

int32_t list_put(struct list *l, const uint8_t *text, size_t text_len)
{
    l->used += text_len;
    return text[0];
}

int main(void)
{
    struct list list = {0};
    const uint8_t text[] = {7, 8, 9};
    assert(add_name(&list, text, 0) == -1 && list.used == 0);
    assert(add_name(&list, text, sizeof text) == 7 && list.used == 3);
}
"""


def run_library(compiler, cc, work, source, driver, header=None):
    work.mkdir()
    pank = work / "example.pank"
    pank.write_text(source, encoding="utf-8")
    path = work / "example"
    sources = [work / "example.c"]
    header_arguments = ()
    if header:
        (work / "product.h").write_text(header, encoding="utf-8")
        header_arguments = ("--c-header", "product.h")
        sources.append(work / "example_extern.c")
    subprocess.run((compiler, "--emit-c-library", path, pank, *header_arguments),
                   check=True, timeout=30)
    driver_path = work / "driver.c"
    driver_path.write_text(driver, encoding="utf-8")
    for optimization in ("-O0", "-O2"):
        executable = work / f"example{optimization}"
        subprocess.run((cc, "-std=c17", "-pedantic-errors", optimization,
                        *sources, driver_path, "-o", executable), check=True, timeout=30)
        subprocess.run((executable,), check=True, timeout=10)
        if not header:
            refused = subprocess.run((executable, "null"), cwd=work,
                                     capture_output=True, timeout=10)
            if refused.returncode != -signal.SIGABRT or b"cfg_find: text" not in refused.stderr:
                raise ValueError(f"The exported NULL guard did not stop: {refused}")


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
        "append_at": example("fn append_at(to: span<write,u8>") + "\n" + APPEND_MAIN,
        "find": example("fn find(s: span<read,u8>") + "\n" + FIND_MAIN,
        "reading": example("struct Sample { count: u8 }") + "\n" + READING_MAIN,
        "ticket": (example("sum Ticket { Vacant, Held(LifetimeDomain), }") +
                   "\nfn main() -> unit { example() }\n"),
        "send": example("struct Unsent { data: HeapArray<u8>, code: i32 }") + "\n" + SEND_MAIN,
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
        print("export", flush=True)
        run_library(compiler, cc, work / "export", example("export(c) fn cfg_value_kind("),
                    EXPORT_DRIVER)
        print("extern", flush=True)
        run_library(compiler, cc, work / "extern", example("extern(c, struct list) type List;"),
                    EXTERN_DRIVER, EXTERN_HEADER)


if __name__ == "__main__":
    main(*sys.argv[1:])
