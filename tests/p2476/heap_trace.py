"""Check what a program does to its allocated nodes, whatever the generated C looks like.

`check` compares every read, write, request and release (heap_trace.c) with steps that the test states from the
source, with every request failing in turn. `broken` changes the generated C, and the same observation must notice."""

import os
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
STRICT = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]

# The places of the generated C that a broken program changes. Both spellings exist until the older path is removed.
RELEASE = r"(?:free|nl_release_one)\((?:\(void \*\))?(nl_[\w.]+)\);"
REQUEST = r"(?:malloc\(\d+\)|nl_allocate_one\(sizeof\(\w+\)\))"
WRITE = r"^\s*\*(nl_\w+) ?= ?(nl_\w+);"
FIELD = r"= ?&\(?(nl_\w+)->f(\d)\)?;"
SOME = r"\{(?:\.tag = 2, \.some = | ?1, ?)(nl_\w+) ?\};"
TARGET = r"= ?\((?:const )?nl_\w+ \*\)(nl_\w+);"  # the pointer of a reference, in the ordinary C only
END = r"^\s*return(?: 0)?;\n\}\s*\Z"
CHOSEN = r"= ?(nl_\w+\.(?:ptr|some));"


def run(command, **settings):
    return subprocess.run([str(word) for word in command], capture_output=True, text=True, timeout=60,
                          env={**os.environ, **settings})


def expected(values, steps, order, links=1, fail=None):
    """The trace of nodes 1.. with u8 `values` and no links, the steps, and the releases in `order`.

    A step "1.0=2" or "1.0=-" replaces a link (reads the old one), "r1.0" reads a field, "-2" releases a node.
    A write of the same value changes nothing that the trace can show."""
    state, lines = {}, []

    def show(k):
        ends = ",".join("-" if to == "-" else f"->{to}" for to in state[k])
        lines.append(f"{k}={ends}|{values[k - 1]}")

    for k in range(1, len(values) + 1):
        if k == fail:
            return "\n".join([*lines, f"x{k}", *(f"-{i}" for i in range(k - 1, 0, -1)), "end", ""])
        lines.append(f"+{k}")
        state[k] = ["-"] * links
        show(k)
    for step in [*steps.split(), *(f"-{k}" for k in order)]:
        change = re.fullmatch(r"(\d)\.(\d)=(\d|-)", step)
        if change:
            node, field = int(change[1]), int(change[2])
            lines.append(f"r{node}.{field}")
            if state[node][field] != change[3]:
                state[node][field] = change[3]
                show(node)
        else:
            lines.append(step)
    return "\n".join([*lines, "end", ""])


def build(cc, root, code, flags, support, name):
    source, exe = root / f"{name}.c", root / name
    source.write_text(code)
    built = []
    for path, options in ((source, flags), *([(support[0], support[1:])] if support else [])):
        built.append(root / f"{name}-{len(built)}.o")
        p = run([cc, *options, "-fno-builtin-malloc", "-fno-builtin-free", "-c", path, "-o", built[-1]])
        assert p.returncode == 0, (name, p.stderr, code)
    link = [flag for flag in flags if flag.startswith("-fsanitize=") and flag != "-fsanitize=thread"]
    p = run([cc, *link, *(["-no-pie"] if link else []), *built,
             *(["-Wl,--wrap=malloc,--wrap=free"] if support else []), "-o", exe])
    assert p.returncode == 0, (name, p.stderr)
    return exe


def tracer(cc, root, code, links, name, strict=True):
    some = 2 if "nl_type_" in code else 1
    return build(cc, root, code, [*(STRICT if strict else ["-std=c17", "-w"]), "-O0", "-fsanitize=thread"],
                 [HERE / "heap_trace.c", *STRICT, f"-DLINKS={links}", f"-DSOME={some}"], name)


def check(cc, sanitizer, root, name, code, values, steps, order, links=1):
    """The program does the steps, also with each request failing, and runs clean when it is only built normally."""
    exe = tracer(cc, root, code, links, name)
    worlds = [None, *range(1, len(values) + 1)]
    for fail in worlds:
        got = run([exe], TRACE_FAIL=str(fail or 0))
        want = expected(values, steps, order, links, fail)
        assert (got.returncode, got.stdout, got.stderr) == (0, want, ""), (name, fail, got, want)
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                                            "-fno-omit-frame-pointer", "-fno-pie"]
    for level in ("-O0", "-O2"):
        exe = build(cc, root, code, [*STRICT, "-DNDEBUG", level, *flags], [HERE.parent / "p2429/trace.c", *STRICT],
                    name + "-plain" + level)
        for fail in worlds:
            got = run([exe], P2429_FAIL=str(fail or 0), P2429_LATER="0")
            want = expected(values, steps, order, links, fail).split()
            events = [{"+": "A", "x": "N", "-": "F"}[line[0]] + line[1:] for line in want if line[0] in "+x-"]
            assert (got.returncode, got.stdout.split(), got.stderr) == (0, events, ""), (name, level, fail, got)
    got = run([build(cc, root, code, [*STRICT, "-O2", *flags], None, name + "-alone")])  # the program alone
    assert (got.returncode, got.stdout, got.stderr) == (0, "", ""), (name, got)


def change(code, pattern, number, new):
    """Replace the match with this number by new(match)."""
    m = list(re.finditer(pattern, code, re.M))[number]
    altered = code[:m.start()] + new(m) + code[m.end():]
    assert altered != code
    return altered


def node(like, number):
    """The address of a node (0: other memory) as a value of the type of `like`."""
    return f"((__typeof__({like}))trace_block({number}))"


def instead(number):
    """Put the address of this node in place of the first group of the match."""
    return lambda m: m[0].replace(m[1], node(m[1], number), 1)


def free(number):
    return f"free((void *)trace_block({number}));"


def before(text):
    return lambda m: text + m[0]


def after(text):
    return lambda m: m[0] + text


def broken(cc, root, name, code, values, steps, order, links=1, fail=None):
    """The changed program is built and run, and its trace is not the one that the source asks for."""
    code = "#include <stddef.h>\n#include <stdint.h>\nuintptr_t trace_block(size_t);\n" + code
    got = run([tracer(cc, root, code, links, "broken-" + name, strict=False)], TRACE_FAIL=str(fail or 0))
    assert got.stdout.startswith(("+1\n", "x1\n")), (name, got)
    assert got.stdout != expected(values, steps, order, links, fail), (name, "was not noticed", got.stdout)
    return got.stdout
