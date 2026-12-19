"""Exercise ordinary fixed Array values and their scoped element operations."""

from pathlib import Path
import resource
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "p2331"))
from run import native, reject


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2338-array-") as tmp:
        root = Path(tmp)

        def case(name):
            directory = root / name
            directory.mkdir()
            return directory

        def derived(name, original, *edits):
            copy = (HERE / f"{original}.nl").read_text()
            for before, after in edits:
                assert copy.count(before) == 1
                copy = copy.replace(before, after)
            path = root / f"{name}.nl"
            path.write_text(copy)
            return path

        for name in (
            "array4-copy", "array4-span", "array-u8-2", "array-empty",
            "array-empty-at-end", "array-nested", "array-option-replace",
            "array-update-exact", "array-update-bound", "by-value-array",
            "guarded-index-named", "array-bound-element", "ordered-subspan-read",
            "ordered-subspan-replace", "array-call-lexical",
            "array-call-retained-body", "array-match-in-loan", "array-write-join",
            "array-value-write-offset", "array-write-skipped-normal",
        ):
            native(compiler, host, sanitizer, HERE / (name + ".nl"), case(name))

        for name, code in (
            ("array-oob", "SPAN-ELEMENT-BOUNDS"),
            ("array-subspan-oob", "SPAN-SUBSPAN-BOUNDS"),
            ("array-other-index", "SPAN-ELEMENT-BOUNDS"),
            ("array-read-mode", "P3-WRITE-REF-REQUIRED"),
            ("array-element-escape", "P8-EXIT-DEPENDENCY"),
            ("array-span-escape", "P8-EXIT-DEPENDENCY"),
            ("array-wrong-count", "ARRAY-INITIALIZER-ARITY"),
            ("array-wrong-extent", "P3-TYPE-MISMATCH"),
            ("array-wrong-member", "ARRAY-ELEMENT-TYPE"),
            ("guarded-replace", "P7-SINGULAR-REF-PRECISION"),
        ):
            reject(compiler, HERE / (name + ".nl"), case(name), code)

        renamed = root / "array-call-renamed.nl"
        renamed.write_text((HERE / "array-call-lexical.nl").read_text()
                           .replace("array_element", "pick_value"))
        native(compiler, host, sanitizer, renamed, case(renamed.stem))

        for name, original, edits in (
            ("array-match-direct", "array-match-in-loan", (
                ("            let picked = read(element(window, index));\n"
                 "            match picked",
                 "            match read(element(window, index))"),
            )),
            ("array-write-join-other-child", "array-write-join", (
                ("replace(element(array_span(root), usize(1)), u8(79))",
                 "replace(element(array_span(root), usize(0)), u8(79))"),
                ("assert(second == u8(79))", "assert(second == u8(54))"),
                ("assert(sibling == u8(31))", "assert(sibling == u8(79))"),
            )),
            ("array-write-skipped-copy", "array-write-skipped-normal", (
                ("if (index == requested && index < len(view))", """let count = len(view);
        let limit = count;
        if (index < limit && requested == index)"""),
            )),
            ("array-write-skipped-else", "array-write-skipped-normal", (
                ("""if (index == requested && index < len(view)) {
            replace(element(view, index), incoming);
            unit
        } else { unit };""", """if (index >= len(view) || index != requested) { unit }
        else { replace(element(view, index), incoming); unit };"""),
            )),
        ):
            native(compiler, host, sanitizer, derived(name, original, *edits), case(name))

        for name, original, code, edits in (
            ("array-call-shadow", "array-call-lexical", "P3-NOT-CALLABLE", (
                ("    let called =", "    let array_element = u8(55);\n    let called ="),
            )),
            ("array-call-arity", "array-call-lexical", "P3-ARITY", (
                ("fn array_element(first: u8, effect: u8) -> u8 {\n    effect;",
                 "fn array_element(first: u8) -> u8 {"),
            )),
            ("array-call-bounds", "array-call-lexical", "SPAN-ELEMENT-BOUNDS", (
                ("replace(element(slot, usize(0))", "replace(element(slot, usize(1))"),
            )),
            ("array-match-bounds", "array-match-in-loan", "SPAN-ELEMENT-BOUNDS", (
                ("index < len", "index <= len"),
            )),
            ("array-match-arm-write", "array-match-in-loan", "RESULT-MATCH-CONTINUATION", (
                ("    loan_read(input)", "    let status = u8(0);\n    loan_read(input)"),
                ("Some(value) => { value }", """Some(value) => {
                loan_write(status) { |target| store(target, u8(1)) };
                value
            }"""),
            )),
            ("array-match-write-loan", "array-match-in-loan", "RESULT-MATCH-PROFILE", (
                ("loan_read(input)", "loan_write(input)"),
            )),
            ("array-write-join-range", "array-write-join", "INTEGER-ARITHMETIC-PRECISION", (
                ("    copy\n", """    let observed = loan_read(copy) { |root|
        read(element(array_span(root), usize(1)))
    };
    observed + u8(180);
    copy
"""),
            )),
            ("array-write-offset-other-value", "array-value-write-offset", "P7-SINGULAR-REF-PRECISION", (
                ("observation == requested && observation < usize(1) && index < len(view)",
                 "requested < usize(1) && index < len(view)"),
            )),
            ("array-write-skipped-oob", "array-write-skipped-normal", "SPAN-ELEMENT-BOUNDS", (
                ("index == requested && index < len(view)",
                 "index == requested && index <= len(view)"),
            )),
        ):
            reject(compiler, derived(name, original, *edits), case(name), code)


if __name__ == "__main__":
    main(*sys.argv[1:])
