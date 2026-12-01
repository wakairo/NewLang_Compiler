"""Trace source scalar locals and formals at each generated function exit."""

import re


def annotated(code):
    functions = re.compile(
        rb"^static (?:void|uint8_t) nl_fn_\d+\(([^\n]+)\)\n\{\n(.*?)^}\n",
        re.M | re.S,
    )
    bindings = re.compile(rb"^    const uint8_t (nl_local_\d+) = ", re.M)
    edits = []
    for fn in functions.finditer(code):
        body = fn[2]
        names = re.findall(rb"uint8_t (nl_local_\d+)", fn[1]) + bindings.findall(body)
        assert names and len(set(names)) == len(names)
        ending = re.search(rb"^    return(?: [^;]+)?;\n\Z", body, re.M)
        assert ending
        placeholders = b",".join([b"%u"] * len(names))
        operands = b", ".join(b"(unsigned)" + name for name in names)
        probe = b'    printf("' + placeholders + b'\\n", ' + operands + b");\n"
        edits.append((fn.start(2) + ending.start(), probe))
    assert edits
    for point, probe in reversed(edits):
        code = code[:point] + probe + code[point:]
    return b"#include <stdio.h>\n" + code
