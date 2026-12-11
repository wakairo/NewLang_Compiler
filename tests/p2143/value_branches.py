"""Selected value branches, actual order and front/backend refusal boundaries."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from scalar_native import negative, positive, target_probe


HERE = Path(__file__).resolve().parent
QUANTITY = HERE.parent / "p2140"

P1654_COPY = {'inline-discard': (('main', 'select_mark'),
                    ['call main',
                     'local 61',
                     'local 1',
                     'local 0',
                     'call select_mark 1',
                     'return select_mark 23',
                     'call select_mark 0',
                     'return select_mark 41']),
 'arm-discard': (('main', 'select_mark'),
                 ['call main',
                  'local 61',
                  'local 1',
                  'local 0',
                  'call select_mark 1',
                  'return select_mark 23',
                  'local 7',
                  'call select_mark 0',
                  'return select_mark 41']),
 'inline-actual': (('main', 'choose'),
                   ['call main',
                    'local 77',
                    'local 1',
                    'local 0',
                    'call choose 1',
                    'return choose 11',
                    'local 11',
                    'call choose 0',
                    'return choose 19',
                    'local 19']),
 'called-from-helper': (('main', 'choose', 'relay'),
                        ['call main',
                         'local 77',
                         'local 1',
                         'local 0',
                         'call relay 1',
                         'call choose 1',
                         'return choose 11',
                         'return relay 11',
                         'local 11',
                         'call choose 0',
                         'return choose 19',
                         'local 19'])}

def main(compiler, host, sanitizer):
    flags = [] if sanitizer == "none" else [
        "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
    ]
    choose = ["call main", "call choose 704 9001 57", "call keep 9001 57",
              "return keep 9001", "return choose 9001", "local 9001",
              "call choose 639 9001 57", "call keep 57 9001", "return keep 57",
              "return choose 57", "local 57", "call keep 9001 57",
              "return keep 9001", "local 9001", "local 57"]
    inline = ["call main"]
    for amount, answer in ((640, 511), (639, 23)):
        inline += ["call count 9", "return count 9", f"call within {amount}",
                   f"return within {int(amount >= 640)}", f"call count {answer}",
                   f"return count {answer}", "call count 7", "return count 7",
                   f"call use 9 {answer} 7", f"return use {answer}", f"local {answer}"]
    inline += ["local 511", "local 23"]
    with TemporaryDirectory(prefix="p2143-") as tmp:
        root = Path(tmp)
        names = ("main", "choose", "keep")
        text = (QUANTITY / "composed.nl").read_text()
        positive(compiler, host, flags, root, QUANTITY / "composed.nl", names, choose)
        explicit = root / "explicit.nl"
        explicit.write_text(text.replace("    if (enough)", "    return // value follows\n    if (enough)")
                            .replace("keep(small, large)\n    }", "keep(small, large)\n    };"))
        positive(compiler, host, flags, root, explicit, names, choose)
        nested = root / "nested-local.nl"
        nested.write_text(text.replace(
            "        let chosen = keep(large, small);\n        chosen",
            "        let large = if (small < large) { keep(large, small) } else { small };\n        large",
        ).replace("        keep(small, large)", "        let large = keep(small, large);\n        large"))
        positive(compiler, host, flags, root, nested, names, choose)

        actuals = ("main", "within", "count", "use")
        original = positive(compiler, host, flags, root, QUANTITY / "inline.nl", actuals, inline)
        trivia = root / "trivia.nl"
        trivia.write_bytes((QUANTITY / "inline.nl").read_text()
                           .replace("{ count(usize(511)) } else", "{ // true arm\n count(usize(511)) }\nelse")
                           .replace("\n", "\r\n").encode())
        assert positive(compiler, host, flags, root, trivia, actuals, inline) == original
        positive(compiler, host, flags, root, QUANTITY / "legacy.nl", ("main", "within"),
                 ["call main", "local 704", "call within 704", "return within 1",
                  "local 9001", "local 9001"])
        target_probe(host, root, "other-size-t", root / "inline.c",
                     "#if SIZE_MAX == UINTMAX_C(65535)\n"
                     "#undef SIZE_MAX\n#define SIZE_MAX UINTMAX_C(255)\n"
                     "#else\n#undef SIZE_MAX\n"
                     "#define SIZE_MAX UINTMAX_C(65535)\n#endif\n",
                     b"NewLang usize target mismatch")
        terminating = QUANTITY / "terminating-arm.nl"
        positive(compiler, host, flags, root, terminating, ("main", "choose"),
                 ["call main", "call choose 704", "return choose 704", "local 704"])
        normal = root / "terminating-arm-normal.nl"
        normal.write_text(terminating.read_text().replace("usize(704)", "usize(27)"))
        positive(compiler, host, flags, root, normal, ("main", "choose"),
                 ["call main", "call choose 27", "return choose 57", "local 57"])
        for name, (functions, expected_trace) in P1654_COPY.items():
            positive(compiler, host, flags, root, HERE / (name + ".nl"),
                     functions, expected_trace)

        byte_case = HERE / "byte-actual.nl"
        trace = ["call main"]
        for value in (19, 71):
            trace += [f"call keep {value}", f"return keep {value}",
                      "call keep 83", "return keep 83",
                      f"call deliver_choice {value} 83", f"return deliver_choice {value}",
                      f"local {value}"]
        trace += ["local 19", "local 71"]
        byte_c = positive(compiler, host, flags, root, byte_case,
                          ("deliver_choice", "keep", "main"), trace)
        unsupported_trivia = root / "block-comment.nl"
        unsupported_trivia.write_bytes(byte_case.read_bytes()
                                       .replace(b"} else {", b"} /* choice */\nelse {")
                                       .replace(b"\n", b"\r\n"))
        negative(compiler, root, unsupported_trivia, 3, 3,
                 b"[P2-LEXICAL-UNSUPPORTED]")
        alternate = root / "byte-trivia.nl"
        alternate.write_bytes(byte_case.read_bytes()
                              .replace(b"} else {", b"} // choice\nelse {")
                              .replace(b"\n", b"\r\n"))
        assert positive(compiler, host, flags, root, alternate,
                        ("deliver_choice", "keep", "main"), trace) == byte_c
        target_probe(host, root, "non-octet", root / "byte-actual.c",
                     "#undef CHAR_BIT\n#define CHAR_BIT 16\n",
                     b"NewLang C17 requires 8-bit bytes")
        positive(compiler, host, flags, root, HERE / "entry-byte.nl", ("main",),
                 ["call main", "local 7", "local 1", "local 39", "local 39"])
        # The original P2137 refusal covered this ordinary helper result.
        two_formals = (HERE.parent / "p2137/two.nl").read_text()
        for bound, selected in ((7, (37, 186)), (1, (186, 37))):
            path = root / f"helper-return-{bound}.nl"
            path.write_text(two_formals.replace(
                "    let saved = left;\n    saved",
                f"    if (usize(2) < usize({bound})) {{ left }} else {{ right }}"))
            first, second = selected
            positive(compiler, host, flags, root, path, ("main", "keep_left"),
                     ["call main", "local 37", "local 186", "call keep_left 37 186",
                      f"return keep_left {first}", f"local {first}", "call keep_left 186 37",
                      f"return keep_left {second}", f"local {second}", "local 37"])
        former_target_refusal = HERE.parent / "p584/conditional_call_unsupported.nl"
        positive(compiler, host, flags, root, former_target_refusal, ("main", "echo"),
                 ["call main", "call echo 0 255", "return echo 0"])
        negative(compiler, root, HERE / "mismatched-arm.nl", 3, 3,
                 b"[P13-IF-RESULT]")
        for name, variant, diagnostic in (
            ("wrong-arm", text.replace("keep(small, large)", "u8(57)"),
             b"[P13-IF-RESULT]"),
            ("wrong-actual", text.replace("keep(small, large)", "keep(u8(57), large)"),
             b"[P3-TYPE-MISMATCH]"),
            ("wrong-arity", text.replace("keep(small, large)", "keep(small)"),
             b"[P3-ARITY]"),
            ("shadowed-callee", text.replace("        keep(small, large)",
                                             "        let keep = large;\n        keep(small, large)"),
             b"[P3-NOT-CALLABLE]"),
        ):
            path = root / (name + ".nl")
            path.write_text(variant)
            negative(compiler, root, path, 3, 3, diagnostic)
    print("u8 and usize IF, selected call order, lexical Copy, target and refusal checks passed")


if __name__ == "__main__":
    main(*sys.argv[1:])
