"""One closed lexical update, three actual scalar observations, and a reader."""

from itertools import product
from pathlib import Path
import runpy

root = Path(__file__).resolve().parent
tests = root.parent
writer = runpy.run_path(str(tests / "p1965" / "fixtures.py"))
reader = runpy.run_path(str(tests / "p1961" / "fixtures.py"))
FORMS = writer["NARROWING"]
SOURCES = {"current": "updated", "displaced": "old_again", "sibling": "sibling"}
READER = """fn report_mode(sample: u8) -> u8 {
    let reported = sample;
    reported
}

"""


def source(count, index, form, origin, *, alias=False):
    original = writer["source"](count, index, FORMS[form])
    name = SOURCES[origin]
    copy = f"    let supplied = {name};\n" if alias else ""
    actual = "supplied" if alias else name
    use = f"    let report = report_mode({actual});\n    let report_copy = report;\n"
    return original.replace("fn main()", READER + "fn main()").replace(
        "    return unit;\n", copy + use + "    return unit;\n")


def positives():
    for count, index, origin, alias in product((3, 4), (0, 1), SOURCES, (False, True)):
        form = tuple(FORMS)[(count - 3 + index + int(alias)) % len(FORMS)]
        selected = 192 if count == 3 else 173
        value = {"current": selected, "displaced": 11, "sibling": 213}[origin]
        test = f"{origin}-{count}-index{index}-{'alias' if alias else 'direct'}"
        oracle = {"count": count, "product": count * 64, "incoming": selected, "index": index,
                  "displaced": 11, "current": selected, "sibling": 213, "origin": origin,
                  "alias": alias, "formal": value, "result": value, "caller_copy": value,
                  "shape": form}
        yield test, source(count, index, form, origin, alias=alias), oracle


def refused():
    seed = source(3, 0, "direct", "current")
    alias = source(3, 0, "direct", "current", alias=True)
    unknown = (3, 3, "P3-UNKNOWN-CALLEE")
    cases = {
        "equal-literal-actual": seed.replace("report_mode(updated)", "report_mode(u8(192))"),
        "pre-loan-byte-actual": seed.replace("report_mode(updated)", "report_mode(incoming)"),
        "same-byte-alias": alias.replace("let supplied = updated;", "let supplied = incoming;"),
        "result-copy-from-actual": seed.replace("let report_copy = report;", "let report_copy = updated;"),
        "same-byte-displaced-copy": seed.replace("let old_again = old;", "let old_again = u8(11);"),
        "wrong-current-field": seed.replace("let updated = original@mode;", "let updated = original@flags;"),
        "wrong-sibling-field": seed.replace("let sibling = original@flags;", "let sibling = original@mode;"),
        "reader-returns-literal": seed.replace("let reported = sample;", "let reported = u8(192);"),
        "read-inside-loan": seed.replace(
            "|writer| replace(writer, incoming)",
            "|writer| let still_borrowed = original@mode; replace(writer, incoming)"),
        "helper-inside-loan": seed.replace(
            "|writer| replace(writer, incoming)",
            "|writer| let from_writer = report_mode(incoming); replace(writer, from_writer)"),
    }
    for name, text in cases.items():
        assert text != (alias if name == "same-byte-alias" else seed)
        yield name, text, unknown
    bad_bound = source(4, 1, "direct", "current").replace("bytes < usize(256)", "bytes < usize(257)")
    yield "insufficient-bound", bad_bound, (3, 3, "NUMERIC-CONVERSION-PRECISION")
    leave = (tests / "p1734" / "source" / "scope-exit.nl").read_text()
    yield "escape-scope", leave, (3, 3, "P8-EXIT-DEPENDENCY")


def donors():
    for count, index, form in ((3, 0, "direct"), (4, 1, "copied")):
        yield f"writer-{count}", writer["source"](count, index, FORMS[form]), (
            writer["oracle"](count, index, 192 if count == 3 else 173))
    for count, form, alias in ((3, "direct", False), (4, "copied", True)):
        yield f"reader-{count}", reader["source"]("scalar", form, count - 2, alias), (
            reader["oracle"]("scalar", form, count - 2, alias, "return"))
