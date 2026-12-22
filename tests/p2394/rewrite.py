"""Rewrite an accepted program to the form that is equivalent under the language.

Every rule keeps `main`, and so every expected value, unchanged.
"""

import re


def closing_brace(text, start):
    depth = 0
    for index in range(start, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if not depth:
            return index
    raise ValueError("unbalanced braces")


def split_commas(text):
    parts, depth, part = [], 0, ""
    for char in text:
        depth += {"<": 1, "(": 1, ">": -1, ")": -1}.get(char, 0)
        if char == "," and not depth:
            parts.append(part)
            part = ""
        else:
            part += char
    return parts + [part] if part.strip() else parts


def functions(text):
    """Yield (start, name, parameters, result, body start, body end)."""
    for match in re.finditer(r"\bfn\s+(\w+)\s*\(", text):
        depth, index = 1, match.end()
        while depth:
            depth += {"(": 1, ")": -1}.get(text[index], 0)
            index += 1
        body = text.index("{", index)
        result = text[index:body].strip()[2:].strip()
        yield match.start(), match[1], text[match.end():index - 1], result, body, closing_brace(text, body)


def variants(text):
    """Map each declared sum to the payload type of its variants."""
    sums = {}
    for match in re.finditer(r"\bsum\s+(\w+)\s*\{([^}]*)\}", text):
        sums[match[1]] = {}
        for variant in split_commas(match[2]):
            name, _, payload = variant.partition("(")
            sums[match[1]][name.strip()] = payload.rpartition(")")[0].strip()
    return sums


def inside_loan(text):
    """Move each allocating body into an unrelated loan that every arm uses."""
    edits = []
    for _, _, _, _, start, end in functions(text):
        body = text[start + 1:end]
        if "try_allocate_one" not in body:
            continue
        assert not re.search(r"\breturn\b", body), "Return cannot leave a loan body"
        body = re.sub(r"=>\s*\{", lambda arm: f"{arm[0]} let nl_seen{arm.start()} = read(nl_guard);"
                      f" assert(nl_seen{arm.start()} == u8(7));", body)
        edits.append((start, end, "{ let nl_held = u8(7); loan_read(nl_held) { |nl_guard|" + body + "} }"))
    for start, end, body in reversed(edits):
        text = text[:start] + body + text[end + 1:]
    return text, len(edits)


def borrowed_arms(text):
    """Match the borrow of a sum parameter; a by-value wrapper serves the callers."""
    sums, edits = variants(text), []
    for start, name, parameters, result, opening, end in functions(text):
        body = text[opening + 1:end]
        formals = [tuple(part.strip() for part in formal.split(":", 1)) for formal in split_commas(parameters)]
        for formal, kind in formals:
            matches = list(re.finditer(rf"\bmatch\s+{formal}\s*\{{", body))
            if kind not in sums and not re.fullmatch(r"Option<\w+>", kind) or \
                    len(matches) != 1 or len(re.findall(rf"\b{formal}\b", body)) != 1:
                continue
            first = matches[0].end() - 1
            last = closing_brace(body, first)
            arms, position, inner = "", 0, body[first + 1:last]
            pattern = re.compile(r"\s*,?\s*(\w+)\s*(?:\(\s*(\w+)\s*\))?\s*=>\s*\{")
            while arm := pattern.match(inner, position):
                close = closing_brace(inner, arm.end() - 1)
                payload = f"nl_payload{position}"
                bound = arm[2] and arm[2] != "_"
                arms += f"\n{arm[1]}" + (f"({payload})" if bound else "(_)" if arm[2] else "") + " => {"
                arms += f" let {arm[2]} = read({payload});" if bound else ""
                arms += inner[arm.end():close] + "},"
                position = close + 1
            assert not inner[position:].strip(" \n,")
            changed = ", ".join(f"{item}: " + (f"ref<read,{typ}>" if item == formal else typ)
                                for item, typ in formals)
            actuals = ", ".join("nl_held" if item == formal else item for item, _ in formals)
            edits.append((start, end, f"fn {name}_borrowed({changed}) -> {result} {{"
                          + body[:first + 1] + arms + body[last:] + "}\n"
                          f"fn {name}({parameters}) -> {result} {{\n"
                          f"    loan_read({formal}) {{ |nl_held| {name}_borrowed({actuals}) }}\n}}"))
            break
    for start, end, body in reversed(edits):
        text = text[:start] + body + text[end + 1:]
    return text, len(edits)


HELPERS = {
    "read": "fn {name}(input: ref<read,{type}>) -> {type} {{ read(input) }}\n",
    "replace": "fn {name}(input: ref<write,{type}>, value: {type}) -> {type} {{ replace(input, value) }}\n",
    "store": "fn {name}(input: ref<write,{type}>, value: {type}) -> unit {{ store(input, value); unit }}\n",
}


def payload_helpers(text):
    """Move each direct operation on a payload ref into an ordinary helper."""
    payloads = {}
    for arms in variants(text).values():
        for name, kind in arms.items():
            if kind:
                payloads.setdefault(name, set()).add(kind)
    for kind in re.findall(r"Option<(\w+)>", text):
        payloads.setdefault("Some", set()).add(kind)
    edits, helpers = set(), {}
    for variant, kinds in payloads.items():
        if len(kinds) != 1:
            continue
        kind = next(iter(kinds))
        for arm in re.finditer(rf"\b{variant}\((\w+)\)\s*=>\s*\{{", text):
            close = closing_brace(text, arm.end() - 1)
            for use in re.finditer(rf"\b(read|replace|store)\(\s*{arm[1]}\s*[,)]", text[arm.end():close]):
                start = arm.end() + use.start()
                name = f"nl_{use[1]}_" + re.sub(r"\W", "_", kind)
                edits.add((start, start + len(use[1]), name))
                helpers[name] = HELPERS[use[1]].format(name=name, type=kind)
    for start, end, name in sorted(edits, reverse=True):
        text = text[:start] + name + text[end:]
    return "".join(helpers.values()) + text, len(edits)


RULES = {"inside-loan": inside_loan, "borrowed-arms": borrowed_arms, "payload-helpers": payload_helpers}
