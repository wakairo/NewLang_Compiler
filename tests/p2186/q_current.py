"""Keep the archived equality and ordering runners with current native coverage."""

from pathlib import Path
import re
import runpy
from tempfile import TemporaryDirectory
import sys


TESTS = Path(__file__).resolve().parents[1]
TRACE = runpy.run_path(str(TESTS / "p2143" / "scalar_native.py"))["positive"]


def observe_unknown(compiler, cc, sanitizer, source):
    flags = [] if sanitizer == "none" else [
        "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}",
        "-fno-sanitize-recover=all",
    ]
    with TemporaryDirectory(prefix="p2186-bare-q-") as directory:
        TRACE(compiler, cc, flags, Path(directory), source, ("main", "same"),
              ["call main", "call same 2 2", "return same 1"])


def observe_unit_if(execute, folder, cc, name, code, sanitizer):
    pattern = r"^    if \((nl_local_\d+)\) \{\n(.*?)^    \} else \{\n"
    (branch,) = list(re.finditer(pattern, code, re.S | re.M))
    truth = int(name == "if_true.nl")
    assert name in ("if_true.nl", "if_false.nl")
    watched = "#include <stdlib.h>\n" + code
    header = branch[0]
    tail = f"    }} else {{\n        if ({branch[1]} != {truth} || {truth}) exit(91);\n"
    changed = header.replace(") {\n", f") {{\n        if ({branch[1]} != {truth} || !{truth}) exit(91);\n", 1)
    assert changed.endswith("    } else {\n")
    changed = changed[:-len("    } else {\n")] + tail
    assert watched.count(header) == 1
    for label, guest in (("plain", code), ("observed", watched.replace(header, changed, 1))):
        execute(folder, cc, name + label, guest, 0, sanitizer)


def replace_exact(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new, 1)


def migrate(text, family):
    if family == "p603":
        old = "        for mode, args in (('check', ['--check']), ('c17', [])):"
        text = replace_exact(text, old, """        if path == 'tests/p504/unknown.nl':
            observe_unknown(compiler, cc, sanitizer, source)
            continue
""" + old)
        # A computation binds before a comparison (#2560).
        old = "        for name, digest in frozen['sources'].items():\n"
        text = replace_exact(text, old, old + """            if name in ('mixed_plus_left.nl', 'mixed_plus_right.nl'):
                continue
""")
        old = "                    if oracle['stage'] == 'source':"
        return replace_exact(text, old, """                    if name in ('call.nl', 'loan.nl', 'field.nl'):
                        phase = {
                            'call.nl': 'error(semantic)[P3-UNKNOWN-CALLEE]',
                            'loan.nl': 'error(semantic)[P3-UNKNOWN-BINDING]',
                            'field.nl': 'error(unsupported)[FIELD-PROFILE]',
                        }[name]
                        require(phase in result.stderr, f'operand boundary {name}: {result.stderr}')
                    elif oracle['stage'] == 'source':""")
    text = replace_exact(text, "USIZE-EQUALITY-SOURCE-PRECISION", "COMPARISON-CHAIN")
    start = text.index('            elif name in ("if_true.nl", "if_false.nl"):')
    end = text.index("            else:\n                status, category, code", start)
    return text[:start] + """            elif name in ("if_true.nl", "if_false.nl"):
                require(checked.returncode == emitted.returncode == 0 and
                        not checked.stdout and not checked.stderr and not emitted.stderr,
                        "ordinary unit IF did not lower")
                public = run([public_probe, str(source)])
                require(public.returncode == 0 and not public.stderr and
                        json.loads(public.stdout.splitlines()[0])["if_checks"] == 1,
                        "genuine IF CHECK evidence missing")
                observe_unit_if(execute, temporary, cc, name, emitted.stdout, sanitizer)
            elif name == "unknown.nl":
                observe_unknown(compiler, cc, sanitizer, source)
""" + text[end:]


if __name__ == "__main__":
    family = sys.argv.pop(1)
    assert family in ("p603", "p504")
    adapter = TESTS / "p1117" / (
        "legacy_native_current_v3.py" if family == "p603" else "legacy_native_current_v2.py")
    if family == "p504":
        sys.argv.insert(1, family)
    code = replace_exact(adapter.read_text(), "sys.argv[0] = str(path)",
                         f"text = migrate(text, {family!r})\nsys.argv[0] = str(path)")
    code = replace_exact(code, "{'__file__': str(path)",
                         "{'observe_unknown': observe_unknown, 'observe_unit_if': observe_unit_if, "
                         "'__file__': str(path)")
    exec(compile(code, str(adapter), "exec"),
         {"__file__": str(adapter), "__name__": "__main__", "migrate": migrate,
          "observe_unknown": observe_unknown, "observe_unit_if": observe_unit_if})
