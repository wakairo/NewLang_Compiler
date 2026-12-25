"""A function that picks one allocation (#2506), beside a heap array.

The array stays alive, waits as an operand, or is picked as well. A right
program releases every allocation once, also after each failed request.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
RUN = runpy.run_path(str(HERE / "run.py"))
HEAP = "HeapArray<u8>"


def release(name):
    return f"let OneBacking {{ allocation, raw }} = {name}; deallocate(allocation, raw);"


PICK = "choose(keep, first, second)"
FIRST, SECOND, KEPT = release("first"), release("second"), release("kept")
HELPERS = f"""fn choose(keep: bool, first: OneBacking, second: OneBacking) -> OneBacking {{
    if (keep) {{ {SECOND} return first; }} else {{ {FIRST} return second; }}
}}
fn number(x: OneBacking) -> usize {{ {release("x")} usize(3) }}
fn one(a: {HEAP}, k: usize) -> usize {{ release_heap(a); k }}
fn array(c: bool, a: {HEAP}, b: {HEAP}) -> {HEAP} {{
    if (c) {{ release_heap(b); return a; }} else {{ release_heap(a); return b; }}
}}
"""
BOTH = f"""match try_heap_array<u8>(usize(2)) {{
    None => {{ let k = number({PICK}); release_heap(a); unit }},
    Some(b) => {{ let h = array(keep, a, b); let k = one(h, number({PICK})); {{}} unit }},
}}"""
# The right body, the wrong one, and the check that stops it.
BODIES = {
    "alive": (f"let k = number({PICK}); release_heap(a); unit",
              f"let k = number({PICK}); unit", "P6-AVAILABILITY-JOIN"),
    "waiting": (f"let k = one(a, number({PICK})); unit",
                f"let k = one(a, number({PICK})); release_heap(a); unit", "P3-USE-AFTER-CONSUME"),
    "dropped": (f"let k = number({PICK}); let j = one(a, k); unit",
                f"let k = one(a, if (keep) {{ let j = number({PICK}); return unit; }} "
                f"else {{ number({PICK}) }}); unit", "P5-OPERAND-OBLIGATION"),
    "leaving": (f"let kept = {PICK}; if (keep) {{ release_heap(a); {KEPT} return unit; }} "
                f"else {{ unit }}; release_heap(a); {KEPT} unit",
                f"let kept = {PICK}; if (keep) {{ {KEPT} return unit; }} "
                f"else {{ unit }}; release_heap(a); {KEPT} unit", "P5-SCOPE-OBLIGATION"),
    "both-picked": (BOTH.replace("{}", ""), BOTH.replace("{}", "release_heap(b);"),
                    "P3-USE-AFTER-CONSUME"),
}


def program(body):
    return HELPERS + f"""fn go(keep: bool) -> unit {{
    match try_heap_array<u8>(usize(5)) {{ None => {{ unit }}, Some(a) => {{
        match try_allocate_one<u32>() {{ None => {{ release_heap(a); unit }}, Some(first) => {{
            match try_allocate_one<u32>() {{
                None => {{ {FIRST} release_heap(a); unit }},
                Some(second) => {{ {body} }},
            }}
        }}, }}
    }}, }}
}}
fn main() -> unit {{ go(true); go(false) }}
"""


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2507-choices-") as temporary:
        work = Path(temporary)
        for name, (right, wrong, code) in BODIES.items():
            file = work / f"{name}.nl"
            file.write_text(program(right))
            RUN["observed"](work, compiler, host, sanitizer, file, dict.fromkeys(range(9)))
            file.write_text(program(wrong))
            result = RUN["SUPPORT"]["run"](compiler, "--check", file)
            assert f"[{code}]".encode() in result.stderr, (name, result)


if __name__ == "__main__":
    main(*sys.argv[1:])
