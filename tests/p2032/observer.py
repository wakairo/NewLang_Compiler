"""Trace source scalar locals and formals at each generated function exit."""

import re


def annotated(code, scalar_types=(b"uint8_t",)):
    scalar = rb"(?:" + b"|".join(re.escape(t) for t in scalar_types) + rb")"
    local = scalar + rb" (nl_local_\d+)"
    functions = re.compile(
        rb"^static (?:void|" + scalar + rb") nl_fn_\d+\(([^\n]+)\)\n\{\n(.*?)^}\n",
        re.M | re.S,
    )
    bindings = re.compile(rb"^    const " + local + rb" = ", re.M)
    edits = []
    for fn in functions.finditer(code):
        body = fn[2]
        names = re.findall(local, fn[1]) + bindings.findall(body)
        assert names and len(set(names)) == len(names)
        ending = re.search(rb"^    return(?: [^;]+)?;\n\Z", body, re.M)
        assert ending
        placeholders = b",".join([b"%ju"] * len(names))
        operands = b", ".join(b"(uintmax_t)" + name for name in names)
        probe = b'    printf("' + placeholders + b'\\n", ' + operands + b");\n"
        edits.append((fn.start(2) + ending.start(), probe))
    assert edits
    for point, probe in reversed(edits):
        code = code[:point] + probe + code[point:]
    return b"#include <stdint.h>\n#include <stdio.h>\n" + code
