"""One allocation site counts once, however often its arm is checked."""

from pathlib import Path
import resource
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))

# Print every trial and release. The FAILED-th trial returns no storage.
TRACE = """#include <stdio.h>
#include <stdlib.h>
static size_t trials;
static void *stored[8];
static void *traced_malloc(size_t size)
{
    const size_t trial = trials++;
    if (trial >= 8) _Exit(9);
    stored[trial] = trial + 1 == FAILED ? NULL : malloc(size);
    fprintf(stderr, "%s %zu\\n", stored[trial] ? "allocate" : "fail", trial);
    return stored[trial];
}
static void traced_free(void *memory)
{
    for (size_t i = 0; i < trials; ++i)
        if (memory && stored[i] == memory) {
            fprintf(stderr, "release %zu\\n", i);
            stored[i] = NULL;
            free(memory);
            return;
        }
    _Exit(10);
}
static void check_released(void)
{
    for (size_t i = 0; i < trials; ++i)
        if (stored[i]) _Exit(11);
}
#define malloc traced_malloc
#define free traced_free
"""

# The source asserts the value of the successful path.
STOPPED = b"NewLang: assertion failed\n"


def trial(missing, present):
    return f"""match try_allocate_one<u8>() {{
        None => {{ {missing} }},
        Some(grant) => {{
            let OneBacking {{ allocation, raw }} = grant;
            {present}
        }},
    }}"""


RELEASE = "deallocate(allocation, raw); "
ONE = trial("u8(9)", RELEASE + "value")
NESTED = trial("u8(9)", f"let inner = {trial('u8(8)', RELEASE + 'value')}; {RELEASE}inner")
LEAK = trial("u8(9)", "value")
NORMAL, RETURN = "{ u8(3) }", "{ return u8(3); }"
# name: selected arm, other arms, suffix after the choice
CHOICES = {
    "one": (ONE, NORMAL, ""),
    "one-return": (ONE, RETURN, ""),
    "bound": (f"let result = {ONE}; result", RETURN, ""),
    "nested": (NESTED, NORMAL, ""),
    "nested-return": (NESTED, RETURN, ""),
    "inside-if": (f"if (value == u8(4)) {{ {ONE} }} else {{ value }}", NORMAL, ""),
    "inside-if-return": (f"if (value == u8(4)) {{ {ONE} }} else {{ return value; }}", RETURN, ""),
}
OVER_LIMIT = {
    "sequence": (f"let first = {ONE}; {ONE}", NORMAL, ""),
    "sequence-return": (f"let first = {ONE}; {ONE}", RETURN, ""),
    "three-nested": (trial("u8(9)", f"let outer = {NESTED}; {RELEASE}outer"), NORMAL, ""),
    "both-arms": (ONE, f"{{ let value = u8(3); {ONE} }}", ""),
    "after-choice": (ONE, NORMAL, ONE),
    "after-choice-return": (ONE, RETURN, ONE),
}
FORMS = ("value-match", "borrowed-match", "borrowed-write-match", "if")


def program(form, choice):
    selected, other, suffix = choice
    if form == "if":
        head, call = "fn observe(value: u8) -> u8", "observe(u8(4))"
        body = f"if (value == u8(4)) {{ {selected} }} else {other}"
    else:
        borrowed = form != "value-match"
        mode = "write" if "write" in form else "read"
        kind = f"ref<{mode},Signal>" if borrowed else "Signal"
        head = f"sum Signal {{ Idle, Reading(u8), Other }}\nfn observe(input: {kind}) -> u8"
        call = f"loan_{mode}(signal) {{ |held| observe(held) }}" if borrowed else "observe(signal)"
        call = "SIGNAL" + call
        payload = "read(held)" if borrowed else "held"
        body = f"""match input {{
        Idle => {other},
        Reading(held) => {{ let value = {payload}; {selected} }},
        Other => {other},
    }}"""
    if suffix:
        body = f"let chosen = {body}; {suffix.replace('value', 'chosen')}"
    setup, call = ("    let signal = Signal::Reading(u8(4));\n", call[6:]) if form != "if" else ("", call)
    return f"{head} {{\n    {body}\n}}\nfn main() -> unit {{\n{setup}    let seen = {call};\n" \
           "    assert(seen == u8(4));\n    unit\n}\n"


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    success, run = SUPPORT["success"], SUPPORT["run"]
    flags = [*SUPPORT["STRICT"], *([] if sanitizer == "none" else [
        f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"])]
    with TemporaryDirectory(prefix="p2421-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = directory.with_suffix(".nl")
            source.write_text(text)
            return source, directory

        def trace(source, directory, failed):
            code = success(compiler, source).decode()
            assert code.count("int main(void)") == 1
            code = f"#define FAILED {failed}\n" + TRACE + code.replace(
                "int main(void)", "int checked_main(void)") + \
                "int main(void)\n{\n    if (atexit(check_released)) return 8;\n    return checked_main();\n}\n"
            (directory / "traced.c").write_text(code)
            success(host, *flags, directory / "traced.c", "-o", directory / "traced")
            result = run(directory / "traced")
            return result.returncode, result.stderr

        for name, choice in CHOICES.items():
            traces = {}
            for form in FORMS:
                source, directory = case(f"{name}-{form}", program(form, choice))
                SUPPORT["native"](compiler, host, sanitizer, source, directory)
                traces[form] = [trace(source, directory, failed) for failed in range(3)]
            expected = traces["value-match"]
            trials = 2 if name.startswith("nested") else 1
            allocated = "".join(f"allocate {i}\n" for i in range(trials))
            released = "".join(f"release {i}\n" for i in reversed(range(trials)))
            assert expected[0] == (0, (allocated + released).encode()), (name, expected)
            assert expected[1][1] == b"fail 0\n" + STOPPED, (name, expected)
            assert trials == 1 or expected[2][1] == b"allocate 0\nfail 1\nrelease 0\n" + STOPPED, (name, expected)
            assert all(item == expected for item in traces.values()), (name, traces)
            print(f"{name}: same trials and releases in every form", flush=True)

        for name, choice in OVER_LIMIT.items():
            for form in FORMS:
                source, directory = case(f"{name}-{form}", program(form, choice))
                SUPPORT["reject"](compiler, source, directory, "ALLOCATED-CARDINALITY-PROFILE")
        for form in FORMS:
            for name, other in (("leak", NORMAL), ("leak-return", RETURN)):
                source, directory = case(f"{name}-{form}", program(form, (LEAK, other, "")))
                SUPPORT["reject"](compiler, source, directory, "P5-SCOPE-OBLIGATION")


if __name__ == "__main__":
    main(*sys.argv[1:])
