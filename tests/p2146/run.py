"""Follow the scoped write reference through real Copy receivers and a known call."""

from itertools import product
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1997" / "run.py"))
invoke, emit, native, check_refusal = (
    support[key] for key in ("invoke", "emit", "native", "check_refusal")
)
annotated = runpy.run_path(str(tests / "p2032" / "observer.py"))["annotated"]
observation = runpy.run_path(str(tests / "support/c17_native_observation.py"))
VALUES = ((46, 179, 233), (91, 0, 219))


def aliases(first, names, indentation):
    lines = []
    for name in names:
        lines.append(f"{indentation}let {name} = {first};\n")
        first = name
    return "".join(lines), first


def source(index, caller=0, callee=0, explicit=False):
    fields = ("limit: u8, stamp: u8", "stamp: u8, limit: u8")[index]
    old, new, sibling = VALUES[index]
    local, designator = aliases("slot", ("target", "target_copy")[:callee], "    ")
    prefix, actual = aliases("permit", ("access", "access_copy")[:caller], "        ")
    returned = "return displaced;" if explicit else "displaced"
    return f"""struct Gauge {{ {fields} }}

fn tune(slot: ref<write,u8>, value: u8) -> u8 {{
{local}    let displaced = replace({designator}, value);
    {returned}
}}

fn main() -> unit {{
    let gauge = Gauge{{stamp: u8({sibling}), limit: u8({old})}};
    let request = u8({new});
    let previous = loan_write(gauge@limit) {{ |permit|
{prefix}        tune({actual}, request)
    }};
    let current = gauge@limit;
    let sibling = gauge@stamp;
    let previous_copy = previous;
    return unit;
}}
"""


def rejected():
    same = source(0, 1, 1)
    yield "escaped", same.replace("tune(access, request)", "access").replace(
        "    let current =", "    let escaped = tune(previous, request);\n    let current =",
    ).replace("let previous_copy = previous;", "let previous_copy = escaped;"), "P8-EXIT-DEPENDENCY"
    yield "read-as-write", same.replace("loan_write(gauge@limit)", "loan_read(request)"), "P3-TYPE-MISMATCH"


def composed():
    same = source(0, 1, 1)
    yield "second-change", same.replace(
        "    displaced\n", "    let again = replace(target, value);\n    displaced\n",
    ), (46, 179), b"179,46,179\n"
    yield "same-number-unrelated-return", same.replace(
        "    displaced\n", "    u8(46)\n",
    ), (46,), b"179,46\n"
    yield "unrelated-loan-item", same.replace(
        "        tune(access, request)", "        let other = request;\n        tune(access, other)",
    ), (46,), b"179,46\n"


def observe_target(code, index, old_values=None):
    """Observe the physical address at the call and at the replacement."""
    origin, = re.findall(
        rb"^        uint8_t \*const nl_local_\d+ = (&nl_local_\d+\.f[01]);$", code, re.M,
    )
    assert origin.endswith(f".f{index}".encode())
    call = re.search(
        rb"^        const uint8_t nl_call_\d+ = (nl_fn_\d+)\((" +
        observation["CALL_OPERAND"].encode() + rb"), [^;]+\);$", code, re.M,
    )
    assert call
    formal, = re.findall(
        rb"^static uint8_t " + call[1] + rb"\(uint8_t \*(?:const )?(nl_local_\d+), [^\n]+\)\n\{",
        code, re.M,
    )
    loads = list(re.finditer(rb"^    const uint8_t nl_replace_old_\d+ = \*(nl_local_\d+);$", code, re.M))
    expected = old_values or (VALUES[index][0],)
    assert len(loads) == len(expected)
    edits = [(call.start(), b"        assert(" + call[2] + b" == " + origin + b");\n")]
    for load, bits in zip(loads, expected, strict=True):
        assert code.count(b"    *" + load[1] + b" = ") == len(loads)
        check = f"    assert({load[1].decode()} == {formal.decode()} && *{formal.decode()} == {bits});\n"
        edits.append((load.start(), check.encode()))
    for at, test in sorted(edits, reverse=True):
        code = code[:at] + test + code[at:]
    return b"#include <assert.h>\n" + annotated(code)


def main(compiler, proof, host, sanitizer):
    partitions = list(product((0, 1), repeat=3)) + [(0, 2, 2), (1, 2, 1)]
    with TemporaryDirectory(prefix="p2146-scoped-ref-copy-") as tmp:
        root = Path(tmp)
        for index, caller, callee in partitions:
            folder = root / f"{index}-{caller}-{callee}"
            folder.mkdir()
            text = source(index, caller, callee, explicit=caller == 2 and index == 1)
            code = emit(compiler, folder, text, True)
            old, new, sibling = VALUES[index]
            observed = invoke(proof, folder / "input.nl")
            expected = f"{index},{old},{new},{sibling},{int(bool(caller))},{int(bool(callee))},1\n"
            assert observed.returncode == 0 and not observed.stderr, observed
            assert observed.stdout == expected.encode(), observed
            assert len(re.findall(rb"^    \*nl_local_\d+ = ", code, re.M)) == 1
            native(folder, host, sanitizer, code, b"")
            trace = f"{new},{old}\n{new},{old},{new},{sibling},{old}\n"
            native(folder, host, sanitizer, observe_target(code, index), trace.encode())
        for name, text, values, helper in composed():
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, text, True)
            if name == "same-number-unrelated-return":
                assert code.count(b"    return 46;\n") == 1
            native(folder, host, sanitizer, code, b"")
            native(folder, host, sanitizer, observe_target(code, 0, values),
                   helper + b"179,46,179,233,46\n")
        for name, text, diagnostic in rejected():
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, text, diagnostic)
    print(f"{len(partitions)} owned one-Change paths; 3 composed cases; 2 semantic refusals preserved output")


if __name__ == "__main__":
    main(*sys.argv[1:])
