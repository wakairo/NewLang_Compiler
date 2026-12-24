"""Run #2417's original linked calls and equivalent ordinary call shapes.

The original is v2417/pank/t2_fn.nl from NewLang_Evidence at
288391f281fcb652e9f3cf9bbb40ad6b6624cb73 (blob a6327f2ff9049813c531e34f89828d7de105ef7a).
"""

import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
TRACE = HERE.parent / "p2429" / "trace.c"
EXPECTED = {
    0: "A1 A2 A3 F2 F3 F1",
    1: "N1",
    2: "A1 N2 F1",
    3: "A1 A2 N3 F2 F1",
}


def run(arguments, **options):
    return subprocess.run(arguments, capture_output=True, text=True, timeout=30, **options)


def succeeded(result):
    if result.returncode or result.stderr:
        raise AssertionError((result.args, result.returncode, result.stdout, result.stderr))


def replace_once(source, before, after):
    if source.count(before) != 1:
        raise AssertionError(before)
    return source.replace(before, after)


def intermediary(source):
    helpers = """fn route_insert(stable: ref<read,LifetimeDomain>, before: Option<ptr<Node>>, node: ptr<Node>) -> unit {
    let borrow = stable;
    insque(node, before, borrow)
}

fn route_remove(stable: ref<read,LifetimeDomain>, node: ptr<Node>) -> unit {
    remque(node, stable)
}

"""
    source = replace_once(source, "fn main() -> unit {", helpers + "fn main() -> unit {")
    for actual, predecessor in (("a", "None"), ("b", "Some(a)"), ("c", "Some(a)")):
        predecessor = f"Option<ptr<Node>>::{predecessor}"
        source = replace_once(source, f"insque({actual}, {predecessor}, s)",
                              f"route_insert(s, {predecessor}, {actual})")
    return replace_once(source, "remque(b, s)", "route_remove(s, b)")


def rename_and_reorder(source):
    source = replace_once(
        source,
        "struct Node { next: Option<ptr<Node>>, prev: Option<ptr<Node>>, payload: u8 }",
        "struct Node { payload: u8, prev: Option<ptr<Node>>, next: Option<ptr<Node>> }",
    )
    names = {"Node": "Entry", "next": "following", "prev": "preceding", "payload": "data",
             "insque": "insert", "remque": "remove", "route_insert": "add_after",
             "route_remove": "disconnect"}
    source = re.sub(r"\b(" + "|".join(names) + r")\b", lambda word: names[word[0]], source)
    for old, new in ((1, 61), (2, 129), (3, 227)):
        source = source.replace(f"u8({old})", f"u8({new})")
    return source


def observe(directory, compiler, host, flags, name, source, expected_trace=EXPECTED):
    path = directory / f"{name}.nl"
    path.write_text(source)
    result = run([compiler, "--check", path])
    succeeded(result)
    assert not result.stdout, result
    generated = directory / f"{name}.c"
    result = run([compiler, "--emit-c17-to", generated, path])
    succeeded(result)
    assert not result.stdout, result
    for optimization in ("-O0", "-O2"):
        exe = directory / f"{name}{optimization}"
        succeeded(run([host, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                       optimization, *flags, generated, TRACE,
                       "-Wl,--wrap=malloc,--wrap=free", "-o", exe]))
        for failure, expected in expected_trace.items():
            env = dict(os.environ, P2429_FAIL=str(failure), P2429_LATER="0")
            native = run([exe], env=env)
            succeeded(native)
            assert " ".join(native.stdout.split()) == expected, (name, optimization, failure, native)


def refuse(directory, compiler, name, source, diagnostic):
    path = directory / f"{name}.nl"
    path.write_text(source)

    def require_check_refusal(outcome):
        assert outcome.returncode == 3 and not outcome.stdout, outcome
        assert f"[{diagnostic}]" in outcome.stderr, outcome

    require_check_refusal(run([compiler, "--check", path]))
    existing, absent = directory / "existing.c", directory / "absent.c"
    original = b"previous C output\n"
    existing.write_bytes(original)
    before = existing.stat()
    for output in (existing, absent):
        require_check_refusal(run([compiler, "--emit-c17-to", output, path]))
    assert existing.read_bytes() == original and not absent.exists()
    after = existing.stat()
    assert (before.st_ino, before.st_mtime_ns) == (after.st_ino, after.st_mtime_ns)


def observe_linked_calls(directory, compiler, host, flags):
    source = (HERE / "t2_fn.nl").read_text()
    forwarded = intermediary(source)
    observe(directory, compiler, host, flags, "original", source)
    observe(directory, compiler, host, flags, "intermediary", forwarded)
    observe(directory, compiler, host, flags, "reordered", rename_and_reorder(forwarded))
    wrong_domain = replace_once(
        source, "let i = loan_read(life) { |s| insque(a, Option<ptr<Node>>::None, s) };",
        """let other = lifetime_domain();
                            let i = loan_read(other) { |s| insque(a, Option<ptr<Node>>::None, s) };
                            finalize_domain(other);""",
    )
    refuse(directory, compiler, "wrong-domain", wrong_domain, "ALLOCATED-DOMAIN-MISMATCH")


def observe_owner_transfer(directory, compiler, host, flags):
    source = (HERE / "transfer.nl").read_text()
    forward = "    release(life, p, owner)\n"
    return_call = "    return release(life, p, owner);\n"
    finalize = "    finalize_domain(life)\n"
    return_unit = "    finalize_domain(life);\n    return unit;\n"
    release = replace_once(source, finalize, return_unit)
    expected_trace = {0: "A1 A2 F1 F2", 1: "N1", 2: "A1 N2 F1"}
    for name, form in (
        ("transfer", source),
        ("transfer-return-call", replace_once(source, forward, return_call)),
        ("transfer-return-unit", release),
        ("transfer-return-both", replace_once(release, forward, return_call)),
    ):
        observe(directory, compiler, host, flags, name, form, expected_trace)
    call = "forward_release(first_owner, first_life, first);"
    for name, resource, diagnostic in (
        ("different-allocation", "owner", "P4-ALLOCATION-MISMATCH"),
        ("different-domain", "life", "P3-DOMAIN-MISMATCH"),
    ):
        first = f"first_{resource}"
        second = f"second_{resource}"
        wrong = replace_once(source, call, call.replace(first, second))
        refuse(directory, compiler, name, wrong, diagnostic)


def main(compiler, host, sanitizer, scenario="links"):
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with TemporaryDirectory(prefix="newlang-linked-calls-") as temporary:
        directory = Path(temporary)
        test = {"links": observe_linked_calls, "owners": observe_owner_transfer}[scenario]
        test(directory, compiler, host, flags)


if __name__ == "__main__":
    main(*sys.argv[1:])
