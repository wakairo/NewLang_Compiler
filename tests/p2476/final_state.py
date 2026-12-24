"""Observe the final state of the local nodes of a program, for tests whose expected state was worked out by hand."""

from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def observed(c, fields, links, count):
    """Print every node at the end of main. The program is otherwise the emitted one."""
    kinds = re.findall(r"^    (?:const )?(nl_type_\d+) nl_local_\d+ = nl_product_\d+;$", c, re.M)
    assert len(set(kinds)) == 1, c
    found = re.findall(rf"^    (?:const )?{kinds[0]} (nl_local_\d+) = nl_(?:product|local)_\d+;$", c, re.M)
    assert len(found) == count, c
    where = "".join(f" : l.some == (uintptr_t)&{name} ? {k}" for k, name in enumerate(found))
    text = ""
    for k, name in enumerate(found):
        text += f'    printf("{k}:");\n'
        for i, field in enumerate(fields):
            at = f"{name}.f{i}"
            if field in links:
                known = where.replace("l.some", f"{at}.some")
                text += f'    printf(" %d", {at}.tag == 1 ? -1{known} : -2);\n'
            else:
                text += f'    printf(" %ju", (uintmax_t){at});\n'
        text += '    puts("");\n'
    end = c.rindex("    return;\n}")
    return "#include <stdio.h>\n" + c[:end] + text + c[end:]


def run_c17(cc, sanitizer, c, want):
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    with TemporaryDirectory(prefix="p2476-") as directory:
        source, exe = Path(directory) / "a.c", Path(directory) / "a"
        source.write_text(c)
        for level in ("-O0", "-O2"):
            for command in ([cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", level, *flags,
                             str(source), "-o", str(exe)], [str(exe)]):
                p = subprocess.run(command, capture_output=True, text=True, timeout=60)
                assert p.returncode == 0 and not p.stderr, (command, p, c)
            assert p.stdout == want, (level, p.stdout, want, c)


def ends_with(emitted, cc, sanitizer, want):
    """The nodes are Node { next, payload } in source order. A link is the number of its target; -1 is None."""
    assert emitted.returncode == 0 and not emitted.stderr, emitted
    run_c17(cc, sanitizer, observed(emitted.stdout, ["next", "payload"], ["next"], want.count("\n")), want)
