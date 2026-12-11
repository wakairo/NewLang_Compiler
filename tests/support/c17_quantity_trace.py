"""Recognize C carriers that can be read by the quantity test observers."""

import re


FUNCTION = re.compile(r"static (?:void|size_t) nl_(?:qty_)?fn_(\d+)\(([^)]*)\)\n")
LOCAL = re.compile(r"( +)(?:const )?(size_t|_Bool) (nl_local_(\d+)) = .*;\n")
BRANCH = re.compile(r"( +)if \((nl_\w+)\) \{\n")
ACTUAL = re.compile(r"( +)(?:const )?(size_t|_Bool) ((nl_actual_\d+)_([01])) = .*;\n")
EXPLICIT_DISCARD = re.compile(r"( +)\(void\)\((nl_local_\d+)\);\n")
BARE_DISCARD = re.compile(r"( +)\(void\)(nl_local_\d+);\n")


def parameters(declaration):
    if declaration == "void":
        return []
    return [arg.split()[-2:] for arg in declaration.split(", ")]


def paired_actual(lines, index):
    """The old trace records staged argument positions for two-argument calls."""
    actual = ACTUAL.fullmatch(lines[index])
    if not actual:
        return None
    indent, _, _, prefix, _ = actual.groups()
    call = re.compile(
        rf"{indent}.*nl_(?:qty_)?fn_\d+\([^)]*\b{prefix}_0\b([^)]*)\);\n")
    for line in lines[index + 1:]:
        use = call.fullmatch(line)
        if use:
            return actual if re.search(rf"\b{prefix}_1\b", use[1]) else None
        if line.startswith(indent + "}"):
            break
    return None


def discard(lines, index):
    """Exclude C's automatic unused-formal and unused-local suppressions."""
    explicit = EXPLICIT_DISCARD.fullmatch(lines[index])
    if explicit:
        return explicit
    bare = BARE_DISCARD.fullmatch(lines[index])
    if not bare or not index:
        return None
    binding = LOCAL.fullmatch(lines[index - 1])
    if binding and binding[3] == bare[2]:
        return None
    first = index
    while first and BARE_DISCARD.fullmatch(lines[first - 1]):
        first -= 1
    if first >= 2 and lines[first - 1] == "{\n":
        function = FUNCTION.fullmatch(lines[first - 2])
        if function and index - first < len(parameters(function[2])):
            return None
    return bare
