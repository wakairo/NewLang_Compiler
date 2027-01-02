"""Real result, source order and scoped field change for ordinary Copy calls."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
tests = here.parent
support = runpy.run_path(str(tests / "p1997" / "run.py"))
invoke, emit, native, check_refusal = (
    support[key] for key in ("invoke", "emit", "native", "check_refusal")
)
annotated = runpy.run_path(str(tests / "p2032" / "observer.py"))["annotated"]

CASES = {
    "roundtrip": ("product 194 71\nsealed 1\n", "71,194\n71,71,194,194\n"),
    "constructed-result": (
        "product 173 61\nproduct 89 149\nsealed 1\n",
        "61,61\n173,173\n149,149\n89,89\n89,149,173\n173,23,61,173\n",
    ),
    "local-replace": (
        "change 1 71 203\nsealed 1\n",
        "change 1 71 203\n203,71,203,194,71\n203,71,194,203\n",
    ),
    "result-and-replace": (
        "product 71 203\nchange 1 194 203\nsealed 1\n",
        "change 1 194 203\n203,71,194,71\n",
    ),
    "shadow-replace": (
        "product 231 188\nchange 0 29 231\nsealed 1\n",
        "change 0 29 231\n231,188,29,188\n",
    ),
    "plain-control": ("sealed 1\n", "1,1,71,194\n2,3,1,71,71,194\n"),
    "forward-product-selected-old": (
        "product unknown ( 1 ) 77\nchange 0 4098 6501\n"
        "product 4098 ( 1 ) 77\nsealed 1\n",
        "change 0 4098 6501\n1,77,4098,1,4098\n",
    ),
    "forward-product-selected-limit": (
        "product unknown ( 0 ) 77\nchange 0 4098 6501\n"
        "product 4098 ( 0 ) 77\nsealed 1\n",
        "change 0 4098 6501\n0,77,9254,0,4098\n",
    ),
    "applied-call": (
        "product ( 17 7729 )\nchange 1 4097 7729\nsealed 1\n",
        "change 1 4097 7729\n7729,17,4097\n",
    ),
    "nested-replace": (
        "product ( 7311 ) 23\nchange 0 ( 4019 ) ( 7311 )\nsealed 1\n",
        "change 0 4019 7311\n23,7311,4019\n",
    ),
    "descendant-replace": (
        "product ( ( 7311 ) 0 ) 23\n"
        "change 0 ( ( 4019 ) 1 ) ( ( 7311 ) 0 )\nsealed 1\n",
        "change 0 4019 7311\n23,0,7311,4019\n",
    ),
    "unit-member": ("product unit\nsealed 1\n", "0\n"),
    "byte-call": ("product 7 126\nsealed 1\n", "126,126,126\n"),
}

# The callee returns the same pointer, and its target keeps its value.
POINTER_MAIN = """fn main() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(bundle) => {
            let life = lifetime_domain();
            let OneBacking { allocation, raw } = bundle;
            let slot = into_slot<u8>(raw);
            let source = loan_read(life) { |stable| initialize(slot, u8(29), stable) };
            let message = load(source);
            let code = message@code;
            assert(code == u8(47));
            let same = turn(message, source);
            let old = loan_read(life) { |stable|
                let place = ref_from_ptr(write, same, stable);
                replace(place, u8(83))
            };
            assert(old == u8(29));
            let now = loan_read(life) { |stable|
                let place = ref_from_ptr(read, source, stable);
                read(place)
            };
            assert(now == u8(83));
            let empty = loan_exclusive_read(life) { |ending| destroy(source, ending) };
            deallocate(allocation, erase_slot<u8>(empty));
            finalize_domain(life);
            unit
        },
    }
}
"""


# An addr is a Copy value that is compared with == and != (sections 4.4 and 9.1), so an ordinary function takes one.
ADDRESS_MAIN = """fn main() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(bundle) => {
            let life = lifetime_domain();
            let OneBacking { allocation, raw } = bundle;
            let slot = into_slot<u8>(raw);
            let source = loan_read(life) { |stable| initialize(slot, u8(29), stable) };
            let seen = addr(source);
            let code = tag(seen, Message { code: u8(47) });
            assert(code == u8(47));
            let again = addr(source);
            assert(seen == again);
            let empty = loan_exclusive_read(life) { |ending| destroy(source, ending) };
            deallocate(allocation, erase_slot<u8>(empty));
            finalize_domain(life);
            unit
        },
    }
}
"""


def trace_change(code, member):
    pointers = dict(re.findall(
        rb"(?:uint8_t|size_t|nl_type_\d+) \*const (nl_local_\d+) = &nl_local_\d+\.f(\d+);",
        code,
    ))
    stores = list(re.finditer(rb"\*(nl_local_\d+) = nl_incoming_(\d+);", code))
    assert len(pointers) == len(stores) == 1
    store = stores[0]
    pointer, incoming = store.groups()
    observation = (
        b'\n        printf("change ' + pointers[pointer] + b' %ju %ju\\n", '
        b"(uintmax_t)nl_replace_old_" + incoming + member + b", (uintmax_t)(*"
        + pointer + b")" + member + b");"
    )
    return code[:store.end()] + observation + code[store.end():]


def main(compiler, owned, host, sanitizer):
    with TemporaryDirectory(prefix="p2155-copy-product-") as directory:
        root = Path(directory)
        for name, (proof, trace) in CASES.items():
            folder = root / name
            folder.mkdir()
            src = here / "source" / f"{name}.nl"
            code = emit(compiler, folder, src.read_text(), True)
            result = invoke(owned, src)
            assert result.returncode == 0 and not result.stderr, result
            assert result.stdout == proof.encode(), result
            assert b"_Static_assert(offsetof(" in code and b"_Alignof(" in code
            if name.startswith("forward-product") or name == "applied-call":
                assert b"sizeof(size_t)" in code and b"_Alignof(size_t)" in code
            native(folder, host, sanitizer, code, b"")
            observed = annotated(code, (b"uint8_t", b"size_t", b"_Bool"))
            if trace.startswith("change "):
                member = {"nested-replace": b".f0",
                          "descendant-replace": b".f0.f0"}.get(name, b"")
                observed = trace_change(observed, member)
            native(folder, host, sanitizer, observed, trace.encode())
        scalar = root / "predicate-only"
        scalar.mkdir()
        current = runpy.run_path(str(tests / "p2186" / "current_native.py"))["observe"]
        current(compiler, scalar, here / "source" / "predicate-only.nl",
                {"before": 1, "after": 0, "copy_before": 1, "copy_after": 0},
                hosts=(host,), sanitizer=sanitizer)

        for name in ("unused-library", "byte-library", "ptr-selected", "ref-selected",
                     "product-ref", "product-applied-ref", "product-ptr-result"):
            path = here / "source" / f"{name}.nl"
            check = invoke(compiler, "--check", path)
            assert check.returncode == 0 and not (check.stdout or check.stderr), check
            no_entry = invoke(compiler, path)
            assert no_entry.returncode == 4 and not no_entry.stdout, no_entry

        definitions = {name: (here / "source" / f"product-ptr-{name}.nl").read_text()
                       for name in ("result", "return")}
        pointer = root / "product-ptr"
        pointer.mkdir()
        native(pointer, host, sanitizer,
               emit(compiler, pointer, definitions["result"]
                    + definitions["return"].replace("struct Message { code: u8 }\n", "")
                                           .partition("fn main()")[0] + POINTER_MAIN, True), b"")

        address = root / "product-addr"
        address.mkdir()
        native(address, host, sanitizer,
               emit(compiler, address, (here / "source/product-addr.nl").read_text() + ADDRESS_MAIN, True), b"")

        for name, diagnostic in (
            ("wrong-actual", "P3-TYPE-MISMATCH"),
            ("wrong-return", "P9-RETURN-TYPE"),
            ("escaping-loan", "P8-EXIT-DEPENDENCY"),
            ("unused-cycle", "PRODUCT-CONTAINMENT-CYCLE"),
            ("authority-member", "PRODUCT-MEMBER-TYPE"),
        ):
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler,
                          (here / "source" / f"{name}.nl").read_text(), diagnostic)

        byte = (here / "source" / "byte-call.nl").read_text()
        for name, text, diagnostic in (
            ("byte-shadowed", byte.replace("    let raw", "    let byte = u8(0);\n    let raw"),
             "P10-RESERVED-NAME"),
            ("function-shadowed", byte.replace("    let result", "    let pass = u8(0);\n    let result"),
             "P3-NOT-CALLABLE"),
            ("byte-ineligible-operand", byte.replace("let raw = u8(126)", "let raw = usize(126)"),
             "NUMERIC-CONVERSION-TYPE"),
            ("byte-u8-identity", byte.replace("input: Envelope<byte>", "input: Envelope<u8>")
                                      .replace(" -> Envelope<byte> ", " -> Envelope<u8> "),
             "P3-TYPE-MISMATCH"),
        ):
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, text, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
