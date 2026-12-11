"""Trace the ordinary Bool call, selected C17 arm and caller's scalar Copies."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "p2143"))
from scalar_native import positive as trace_native
support = runpy.run_path(str(here.parent / "p1984" / "run.py"))
emit, native = (support[name] for name in ("emit", "native"))
reject_check = runpy.run_path(str(here.parent / "p2067" / "run.py"))["reject_check"]


def observe(code):
    functions = re.compile(
        rb"^static (void|_Bool) nl_fn_\d+\(([^\n]+)\)\n\{\n(.*?)^}\n",
        re.M | re.S,
    )

    def function(match):
        body = match[3]
        if match[1] == b"_Bool":
            parameter = re.fullmatch(rb"(?:const )?(?:_Bool|size_t) (nl_local_\d+)", match[2])
            assert parameter, match[0]
            body, returns = re.subn(rb"^    return ([^;]+);$",
                                   rb"    return observe_result(\1);", body, flags=re.M)
            assert returns == 1, body
            body = b'    printf("actual %zu\\n", (size_t)' + parameter[1] + b');\n' + body
        else:
            body, choices = re.subn(rb"\? (164) : (53)\)",
                                   rb"? observe_arm(\1) : observe_arm(\2))", body)
            if not choices:
                body, choices = re.subn(rb"^(        nl_if_(?:result_\d+|value_\d+_\d+) = )([^;]+);$",
                                       rb"\1observe_arm(\2);", body, flags=re.M)
                assert choices == 2, body
            else:
                assert choices == 1, body
            copies = re.findall(rb"^    const uint8_t (nl_local_\d+) = ", body, re.M)
            original = re.findall(rb"^    const (?:_Bool|size_t) (nl_local_\d+) = ",
                                  body, re.M)[-1]
            assert len(copies) == 2, body
            observation = (b'    printf("caller %u %u %zu\\n", (unsigned)' + copies[0] +
                           b", (unsigned)" + copies[1] + b", (size_t)" + original + b");\n")
            end = body.rfind(b"    return;\n")
            end = end if end >= 0 else len(body)
            body = body[:end] + observation + body[end:]
        return match[0][:match.start(3) - match.start()] + body + b"}\n"

    code, count = functions.subn(function, code)
    assert count in (2, 3)
    return rb"""#include <stdint.h>
#include <stdio.h>
static uint8_t observe_arm(uint8_t value)
{
    printf("arm %u\n", (unsigned)value);
    return value;
}
static _Bool observe_result(_Bool value)
{
    printf("return %u\n", (unsigned)value);
    return value;
}
""" + code


def positives(named):
    direct = named.replace("    let answer = retain_ready(ready);\n    let decision = answer;\n", "")
    direct = direct.replace("if (decision)", "if (retain_ready(ready))")
    relay = """fn relay_ready(input: bool) -> bool {
    let answer = retain_ready(input);
    return answer;
}

"""
    forwarded = named.replace("fn main()", relay + "fn main()")
    forwarded = forwarded.replace("    let answer = retain_ready(ready);",
                                  "    let answer = relay_ready(ready);")
    local = named.replace("{ u8(164) } else { u8(53) }",
                          "{ let preferred = u8(164); preferred } else { let deferred = u8(53); deferred }")
    for shape, source, calls in (("named", named, 1), ("direct", direct, 1),
                                 ("relay", forwarded, 2), ("arm-local", local, 1)):
        for value, left, selected in ((1, 7, 164), (0, 22, 53)):
            text = source.replace("usize(7)", f"usize({left})")
            yield f"{shape}-{value}", text, value, value, selected, calls

    comparison = named[named.index("fn main()"):]
    comparison = comparison.replace(
        "    let ready = usize(7) < usize(19);\n"
        "    let answer = retain_ready(ready);\n    let decision = answer;\n",
        "    let pending = usize(7);\n    let decision = quota_ready(pending);\n",
    ).replace("let retained = ready;", "let retained = pending;")
    for shape, body in (
        ("compare-bound", "    let allowed = pending < usize(19);\n"
                          "    let retained = allowed;\n    retained"),
        ("compare-tail", "    pending < usize(19)"),
        ("compare-return", "    return pending == usize(7);"),
        ("compare-copy-return", "    let allowed = pending < usize(19);\n"
                                "    return allowed;"),
    ):
        text = comparison
        if shape != "compare-bound":
            text = text.replace("    let decision = quota_ready(pending);\n", "")
            text = text.replace("if (decision)", "if (quota_ready(pending))")
        for value, left, selected in ((1, 7, 164), (0, 22, 53)):
            fn = f"fn quota_ready(pending: usize) -> bool {{\n{body}\n}}\n\n"
            caller = text.replace("usize(7)", f"usize({left})")
            yield f"{shape}-{value}", fn + caller, value, left, selected, 1
            if shape in ("compare-return", "compare-copy-return"):
                commented = body.replace("    return ",
                                         "    return // The checked operand follows.\n        ", 1)
                if not value:
                    commented += "\n    let unused = pending == usize(91);\n    unused"
                yield (f"{shape}-comment-{value}", fn.replace(body, commented, 1) + caller,
                       value, left, selected, 1)


def main(compiler, host, sanitizer):
    source = (here / "named.nl").read_text()
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name, text, value, actual, selected, calls in positives(source):
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, text, True)
            if "-comment-" in name:
                plain = name.replace("-comment-", "-")
                assert code == (root / plain / "existing.c").read_bytes(), name
            expected = (f"actual {actual}\n" * calls + f"return {value}\n" * calls +
                        f"arm {selected}\ncaller {selected} {selected} {actual}\n").encode()
            native(folder, host, sanitizer, code, b"")
            native(folder, host, sanitizer, observe(code), expected)

        computed = next(text for name, text, *_ in positives(source)
                        if name == "compare-bound-1")
        commented = next(text for name, text, *_ in positives(source)
                         if name == "compare-return-comment-1")
        flags = [] if sanitizer == "none" else [
            "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
        ]
        independent = source.replace("if (decision)", "if (ready)")
        second = source.replace(
            "    let observed = selected;", "    let extra = if (decision) { u8(152) } "
            "else { u8(87) };\n    let observed = selected;")
        inline = computed.replace("quota_ready(pending);", "quota_ready(usize(7));")
        commented_inline = commented.replace("quota_ready(pending)", "quota_ready(usize(7))")
        for name, text, helper, original, actual, returned, locals_after in (
            ("independent-condition", independent, "retain_ready", 1, 1, 1,
             (1, 1, 164, 164, 1)),
            ("independent-opposite", independent.replace("    retained\n", "    usize(7) < usize(2)\n"),
             "retain_ready", 1, 1, 0, (0, 0, 164, 164, 1)),
            ("second-if", second, "retain_ready", 1, 1, 1, (1, 1, 164, 152, 164, 1)),
            ("inline-usize-actual", inline, "quota_ready", 7, 7, 1, (1, 164, 164, 7)),
            ("commented-inline-usize-actual", commented_inline, "quota_ready", 7, 7, 1,
             (164, 164, 7)),
            ("commented-different-actual", commented_inline.replace("quota_ready(usize(7))", "quota_ready(usize(8))"),
             "quota_ready", 7, 8, 0, (53, 53, 7)),
        ):
            path = root / (name + ".nl")
            path.write_text(text)
            trace_native(compiler, host, flags, root, path, ("main", helper),
                         ["call main", f"local {original}", f"call {helper} {actual}",
                          f"return {helper} {returned}",
                          *(f"local {value}" for value in locals_after)])
        outside = root / "conditional-comparator"
        outside.mkdir()
        path = outside / "input.nl"
        path.write_text(computed.replace(
            "    retained\n", "    if (retained) { retained } else { retained }\n"))
        trace_native(compiler, host, flags, outside, path, ("main", "quota_ready"),
                     ["call main", "local 7", "call quota_ready 7",
                      "return quota_ready 1", "local 1", "local 164",
                      "local 164", "local 7"])

        for name, text, diagnostic in (
            ("wrong-actual", source.replace("retain_ready(ready);", "retain_ready(u8(7));"),
             b"[P3-TYPE-MISMATCH]"),
            ("wrong-condition", source.replace("if (decision)", "if (u8(7))"),
             b"[P13-IF-CONDITION]"),
            ("wrong-return-type", commented.replace("pending == usize(7);", "u8(7);"),
             b"[P9-RETURN-TYPE]"),
            ("shadowed", source.replace("    let answer =", "    let retain_ready = ready;\n    let answer ="),
             b"[P3-NOT-CALLABLE]"),
        ):
            folder = root / name
            folder.mkdir()
            reject_check(compiler, folder, text, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
