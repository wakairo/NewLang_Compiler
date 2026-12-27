"""A field read directly is the number that the place held then, and no later write reaches back to it."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
RELATIONS = runpy.run_path(str(HERE.parent / "p2493" / "relations.py"))
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
native, reject = SUPPORT["native"], SUPPORT["reject"]
program, alone, room, USES = (RELATIONS[name] for name in ("program", "alone", "room", "USES"))
ROOM = RELATIONS["ROOM"]
# w stands for any number that the length does not limit.
PUT = """fn put(b: ref<write,Room>, x: usize, c: bool) -> unit { if (c) { store(b, Room { mark: u8(1), left: x, other: x }) } else { unit } }
fn show(b: ref<read,Room>) -> usize { read(b@other) }
"""


def write(field, value):
    return f"loan_write(b@{field}) {{ |z| store(z, {value}) }}; "


def on(condition, statement):
    return f"if ({condition}) {{ {statement}unit }} else {{ unit }}; "


def twice(body, last):
    return f"loop (j = usize(0)) {{ if (j < usize(2)) {{ {body}continue(j + usize(1)); }} else {{ {last} }} }}"


def small(value):
    """A number that a loop changed has no bound of its own."""
    return f"let u = {value}; let v = if (u <= usize(9)) {{ u }} else {{ return u8(0); }};"


BOX = f"let b = {room()}; "
# The first carry of a pair gives v the remaining number. The second differs in what one write does.
PAIRS = {
    "read": (BOX + "let v = b@left;", BOX + "let v = b@other;"),
    "written-before": (f"let b = {room('w')}; " + write("left", ROOM) + "let v = b@left;",
                       BOX + write("left", "w") + "let v = b@left;"),
    "written-after": (BOX + "let v = b@left; " + write("left", "w"),
                      BOX + "let u = b@left; " + write("left", "w") + "let v = b@left;"),
    "written-in-arm": (BOX + on("c", write("other", "w")) + "let v = b@left;",
                       BOX + on("c", write("left", "w")) + "let v = b@left;"),
    "written-in-other-arm": (BOX + "if (c) { unit } else { " + write("other", "w") + "unit }; let v = b@left;",
                             BOX + "if (c) { unit } else { " + write("left", "w") + "unit }; let v = b@left;"),
    "read-in-arm": (BOX + "let v = if (c) { b@left } else { usize(0) };",
                    BOX + "let v = if (c) { " + write("left", "w") + "b@left } else { usize(0) };"),
    "written-in-loop": (BOX + twice(write("other", "w"), "break unit;") + "; let v = b@left;",
                        BOX + twice(write("left", "w"), "break unit;") + "; " + small("b@left")),
    "read-in-loop": (BOX + "let v = " + twice("", "break b@left;") + ";",
                     BOX + small(twice(write("left", "w"), "break b@left;"))),
    "read-before-write-in-loop": (
        BOX + "let v = " + twice("let u = b@left; " + write("other", "u"), "let u = b@left; break u;") + ";",
        BOX + small(twice("let u = b@left; " + write("left", "w"), "let u = b@left; break u;"))),
    "written-by-call": (BOX + "let v = b@left; loan_write(b) { |r| put(r, w, c) };",
                        BOX + "loan_write(b) { |r| put(r, w, c) }; let v = b@left;"),
    "seen-by-call": (BOX + "let u = loan_read(b) { |r| show(r) }; let v = b@left;",
                     BOX + "let v = loan_read(b) { |r| show(r) };"),
    "copied": (BOX + "let k = b; " + write("left", "w") + "let v = k@left;",
               f"let k = {room('w')}; " + BOX + write("left", "w") + "let v = k@left;"),
    "written-by-payload": (BOX + f"let o = Option<usize>::Some({ROOM}); let v = match o {{ None => {{ usize(0) }}, "
                           "Some(kept) => { " + write("left", "kept") + "b@left }, };",
                           BOX + "let o = Option<usize>::Some(w); let v = match o { None => { usize(0) }, "
                           "Some(kept) => { " + write("left", "kept") + "b@left }, };"),
}
# No execution reaches the last arm. The first test alone proves its read, in CHECK and before code generation.
AGREED = """fn f(s: span<read,usize>, n: usize, z: usize, c: bool) -> usize {
    if (n >= len(s)) { return usize(77); } else { unit };
    let y = if (c) { let r = loop (p = len(s), q = z) { break q; }; r } else { return usize(76); };
    if (z != len(s)) { return usize(77); } else { unit };
    if (z == n) { read(element(s, n)) } else { y }
}
fn main() -> unit {
    let a = Array<usize,2>{usize(1), usize(3)};
    let n = loan_read(a) { |x| read(element(array_span(x), usize(0))) };
    let r = loan_read(a) { |x| f(array_span(x), n, if (n < usize(9)) { n + usize(1) } else { n }, true) };
    unit
}
"""
# Nothing enters the last arm, so its subtraction needs no proof. With a larger bound something enters it.
CONTRADICTED = """struct Room { left: usize, other: usize }
fn f(n: usize, z: usize) -> usize {
    let w = Room { left: z, other: usize(0) };
    assert(w@left < usize(3));
    if (n < w@left) { return usize(0); } else { unit };
    if (w@left < usize(9)) { usize(0) } else { let q = w@left + usize(5); n - q }
}
fn main() -> unit { unit }
"""


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2506-fields-") as temporary:
        directory = Path(temporary)
        for name, (kept, lost) in PAIRS.items():
            for kind, (use, code) in USES.items():
                path = directory / f"{name}-{kind}.nl"
                path.write_text(program(kept, use, PUT))
                native(compiler, host, sanitizer, path, directory)
                path.write_text(alone(program(lost, use, PUT)))
                outputs = directory / f"{name}-{kind}"
                outputs.mkdir()
                reject(compiler, path, outputs, code)
        path = directory / "agreed.nl"
        path.write_text(AGREED)
        native(compiler, host, sanitizer, path, directory)
        path = directory / "contradicted.nl"
        path.write_text(CONTRADICTED)
        outputs = directory / "contradicted"
        outputs.mkdir()
        assert SUPPORT["run"](compiler, "--check", path).returncode == 0
        assert CONTRADICTED.count("w@left < usize(3)") == 1
        path.write_text(CONTRADICTED.replace("w@left < usize(3)", "w@left < usize(10)"))
        reject(compiler, path, outputs, "USIZE-SUBTRACTION-PRECISION")


if __name__ == "__main__":
    main(*sys.argv[1:4])
