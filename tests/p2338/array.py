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
            "array-branch-copy-offset", "array-branch-whole-span",
            "array-branch-other-span", "array-other-length-skipped",
            "array-other-length-only", "array-same-span-calls",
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
            ("array-other-length-ambiguous", "P7-SINGULAR-REF-PRECISION"),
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
            ("array-branch-other-with-literal", "array-branch-other-span", (
                ("i == requested && i < len(other)",
                 "i == requested && i < usize(1) && i < len(other)"),
            )),
            ("array-branch-other-copy", "array-branch-other-span", (
                ("if (i == requested && i < len(other)) {",
                 "let checked_i = i;\n        if (checked_i == requested && checked_i < len(other)) {"),
                ("let index = i + usize(1);",
                 "let index = checked_i + usize(1);"),
            )),
            ("array-branch-other-reversed", "array-branch-other-span", (
                ("i == requested && i < len(other)",
                 "i < len(other) && i == requested"),
            )),
            ("array-other-length-copied", "array-other-length-skipped", (
                ("if (index == requested && index < len(other) && index < usize(2)) {",
                 "let count = len(other);\n        let limit = count;\n"
                 "        if (index == requested && index < limit && index < usize(2)) {"),
            )),
            ("array-other-length-direct", "array-other-length-skipped", (
                ("index < len(other) && index < usize(2)",
                 "index < len(subspan(view, usize(0), usize(1))) && index < usize(2)"),
            )),
            ("array-same-span-copy", "array-same-span-calls", (
                ("if (index < len(window)) {\n            replace(element(window, index), incoming);",
                 "let alias = window;\n        let count = len(alias);\n"
                 "        let position = index;\n        if (count > position) {\n"
                 "            let target = element(window, index);\n"
                 "            let cell = target;\n            replace(cell, incoming);"),
            )),
            ("array-same-span-skip-first", "array-same-span-calls", (
                ("    let written = update(original, usize(0), u8(72));",
                 "    let first = update(original, usize(2), u8(199));\n"
                 "    let written = update(first, usize(0), u8(72));"),
            )),
            ("array-same-span-whole", "array-same-span-calls", (
                ("        let window = subspan(array_span(root), usize(1), usize(2));\n"
                 "        if (index < len(window)) {\n"
                 "            replace(element(window, index), incoming);",
                 "        if (index < len(array_span(root))) {\n"
                 "            replace(element(array_span(root), index), incoming);"),
                ("update(original, usize(0), u8(72))",
                 "update(original, usize(1), u8(72))"),
                ("update(written, usize(2), u8(199))",
                 "update(written, usize(3), u8(199))"),
                ("update(skipped, usize(1), u8(97))",
                 "update(skipped, usize(2), u8(97))"),
            )),
            ("array-same-span-current", "array-same-span-calls", (
                ("    let later = update(skipped, usize(1), u8(97));",
                 "    let also_skipped = update(original, usize(2), u8(199));\n"
                 "    let same = loan_read(also_skipped) { |root|\n"
                 "        read(element(array_span(root), usize(1)))\n    };\n"
                 "    let total = same + u8(120);\n"
                 "    assert(total == u8(174));\n"
                 "    let later = update(skipped, usize(1), u8(97));"),
            )),
            ("array-branch-copy-reversed", "array-branch-copy-offset", (
                ("checked_i == requested && checked_i < usize(1)",
                 "checked_i < usize(1) && requested == checked_i"),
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
            ("array-other-length-equal", "array-other-length-skipped", "P7-SINGULAR-REF-PRECISION", (
                ("index < len(other) && index < usize(2)",
                 "index <= len(other) && index < usize(2)"),
            )),
            ("array-same-span-inclusive", "array-same-span-calls", "SPAN-ELEMENT-BOUNDS", (
                ("if (index < len(window)) {\n            replace",
                 "if (index <= len(window)) {\n            replace"),
            )),
            ("array-same-span-reached-ambiguous", "array-same-span-calls", "P7-SINGULAR-REF-PRECISION", (
                ("    let written = update(original, usize(0), u8(72));",
                 "    let position = if (u8(12) < u8(13)) { usize(0) } else { usize(1) };\n"
                 "    let written = update(original, position, u8(72));"),
            )),
        ):
            reject(compiler, derived(name, original, *edits), case(name), code)


if __name__ == "__main__":
    main(*sys.argv[1:])
