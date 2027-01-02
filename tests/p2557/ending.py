"""A function takes the authority to end what a Domain governs (§12.1, #2557).

usage: ending.py NEWLANGC CC SANITIZER

The call gives the formal a child of the exclusive ref, so the caller can give it again afterwards."""
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
FLAGS = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
if sanitizer != "none":
    FLAGS += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]

ENDING = "exclusive ref<read,LifetimeDomain>"
TYPES = "struct N { v: u8, k: u8 }\nstruct B { y: ptr<N>, a: Allocation }\n"
FIN = (f"fn fin(b: B, z: {ENDING}) -> unit {{ let B {{ y, a }} = b; let e = destroy(y, z); "
       "deallocate(a, erase_slot<N>(e)) }\n")
LOOSE = (f"fn loose(y: ptr<N>, a: Allocation, z: {ENDING}) -> unit {{ let e = destroy(y, z); "
         "deallocate(a, erase_slot<N>(e)) }\n")
BOTH = f"fn both(a: B, b: B, z: {ENDING}) -> unit {{ fin(a, z); fin(b, z) }}\n"
LOOK = f"fn look(z: {ENDING}) -> unit {{ unit }}\n"
# d governs a. LIFE governs b.
GO = """export(c) fn go(c: bool, n: usize) -> u8 { match try_allocate_one<N>() { None => { u8(0) }, Some(g) => {
  let OneBacking { allocation: a1, raw: r1 } = g; let s1 = into_slot<N>(r1); match try_allocate_one<N>() {
  None => { deallocate(a1, erase_slot<N>(s1)); u8(0) }, Some(h) => {
    let OneBacking { allocation: a2, raw: r2 } = h; let s2 = into_slot<N>(r2);
    let d = lifetime_domain(); let f = lifetime_domain();
    let y1 = loan_read(d) { |s| initialize(s1, N { v: u8(1), k: u8(2) }, s) };
    let y2 = loan_read(LIFE) { |s| initialize(s2, N { v: u8(3), k: u8(4) }, s) };
    BODY finalize_domain(d); finalize_domain(f); RESULT }, } }, } }
fn main() -> unit { unit }
"""
PACKED = "let a = B { y: y1, a: a1 }; let b = B { y: y2, a: a2 }; "
LOAN = "loan_exclusive_read(%s) { |z| %s }; "
READ = "let v = loan_read(d) { |s| let q = ref_from_ptr(read, y2, s); read(q@v) }; "


def program(functions, body, life="d", result="u8(7)"):
    return TYPES + functions + GO.replace("BODY", body).replace("LIFE", life).replace("RESULT", result)


def packed(body, functions="", **names):
    return program(FIN + functions, PACKED + LOAN % ("d", body), **names)


RIGHT = [
    ("the same authority twice", packed("fin(a, z); fin(b, z)")),
    ("two Domains", program(FIN, PACKED + LOAN % ("d", "fin(a, z)") + LOAN % ("f", "fin(b, z)"), "f")),
    ("handed on", packed("both(a, b, z)", BOTH)),
    ("a function and destroy", packed("fin(a, z); let B { y, a: m } = b; let e = destroy(y, z); "
                                      "deallocate(m, erase_slot<N>(e))")),
    ("in a loop", packed("loop (i = usize(0)) { look(z); if (i < n) { continue(i + usize(1)); } else "
                         "{ break unit; } }; fin(a, z); fin(b, z)", LOOK)),
    ("moved inside", packed("fin(a, z); fin(b, z)").replace("destroy(y, z)", "{ let w = z; destroy(y, w) }")),
    ("moved by the caller", packed("let w = z; fin(a, w); fin(b, w)")),
    ("the selected owner", packed("fin(if (c) { fin(b, z); a } else { fin(a, z); b }, z)")),
    ("a pointer and its Allocation", program(LOOSE, LOAN % ("d", "loose(y1, a1, z); loose(y2, a2, z)"))),
    ("the other root stays", program(FIN, PACKED + LOAN % ("d", "fin(a, z)") + READ + LOAN % ("d", "fin(b, z)"),
                                     result="v + u8(4)")),
]
TWICE = f"fn twice(z: {ENDING}, w: {ENDING}) -> unit {{ unit }}\n"
ALL = "fin(a, z); fin(b, z)"
WRONG = [
    ("the other Domain", "P3-DOMAIN-MISMATCH", packed(ALL, life="f")),
    ("an old pointer", "P3-STALE-POINTER", program(FIN, PACKED + LOAN % ("d", ALL) + READ)),
    ("a root that stays", "P3-GOVERNED-ROOTS-LIVE", packed("fin(a, z)")),
    ("one owner twice", "P3-USE-AFTER-CONSUME", packed("fin(a, z); fin(a, z)")),
    ("one pointer twice", "P3-STALE-POINTER", program(LOOSE, LOAN % ("d", "loose(y1, a1, z); loose(y1, a2, z)"))),
    ("the Allocation of another", "P4-ALLOCATION-MISMATCH",
     program(LOOSE, LOAN % ("d", "loose(y1, a2, z); loose(y2, a1, z)"))),
    ("one authority for two formals", "P3-SUSPENDED-AUTHORITY", packed(ALL + "; twice(z, z)", TWICE)),
    ("an ordinary ref", "P3-TYPE-MISMATCH", packed(ALL).replace("loan_exclusive_read(d)", "loan_read(d)")),
    ("a formal that is an ordinary ref", "P3-TYPE-MISMATCH",
     packed(ALL + "; look(z)", LOOK.replace("exclusive ", ""))),
    ("moved, then used", "P3-USE-AFTER-CONSUME", packed(ALL).replace("let e = destroy", "let w = z; let e = destroy")),
    ("moved by the caller, then used", "P3-USE-AFTER-CONSUME", packed("fin(a, z); let w = z; fin(b, z)")),
    ("a slot that stays", "P5-SCOPE-OBLIGATION", packed(ALL).replace("deallocate(a, erase_slot<N>(e)) }", "unit }")),
    ("returned", "P8-SIGNATURE-PRECISION", packed(ALL, f"fn back(z: {ENDING}) -> {ENDING} {{ z }}\n")),
]


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, timeout=100)


with tempfile.TemporaryDirectory() as name:
    source, stem, test = Path(name) / "ending.nl", Path(name) / "ending", Path(name) / "test.c"
    test.write_text('#include "ending.h"\nint main(void) { for (int c = 0; c < 2; ++c) '
                    "for (size_t n = 0; n < 3; ++n) if (go(c, n) != 7) return 1;\n    return 0; }\n")
    for reason, text in RIGHT:
        source.write_text(text)
        for command in ((newlangc, "--check", source), (newlangc, "--emit-c-library", stem, source),
                        (cc, *FLAGS, f"{stem}.c", test, "-o", stem), (stem,)):
            result = run(*command)
            if result.returncode:
                raise SystemExit(f"{reason}: {command}\n{result.stderr}{text}")
    for reason, code, text in WRONG:
        source.write_text(text)
        result = run(newlangc, "--check", source)
        if result.returncode != 3 or f"[{code}]" not in result.stderr:
            raise SystemExit(f"{reason}: expected {code}\n{result.stderr}{text}")
print(f"p2557: {len(RIGHT)} programs end owners in a function, and {len(WRONG)} are refused")
