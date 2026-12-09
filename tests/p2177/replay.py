"""Replay the frozen sources and value oracle on the current CLI output."""

import hashlib
from pathlib import Path
import re
import runpy
import shutil
import sys
from tempfile import TemporaryDirectory

from run import TESTS, emit, native


FROZEN = runpy.run_path(str(TESTS / "r-trial9-native-if" / "run.py"))
PRIOR_C = {
    "N01": (2993, "89782576f40e226e7627478ee35856d48be3cae0bd29d7160a48ac344a3f9765"),
    "N11": (3365, "cb46a9d02cf2d9822d09ea9a14d2e5480c06ead68a7b97d9f4ba4af79b53e56a"),
}


C_BODY = re.compile(r"^static (\w+) (nl_fn_\d+)\([^;\n]*\)\n\{\n(.*?)^\}", re.M | re.S)
CALL = re.compile(r"\b(nl_fn_\d+)\(")
STRUCT = re.compile(r"struct\s+(\w+)\s*\{([^}]*)\}")
SOURCE_FUNCTION = re.compile(r"\bfn\s+(\w+)\([^)]*\)\s*->\s*(\w+)")
C_CARRIER = re.compile(r"typedef struct \{ ([^}]+)\} (nl_type_\d+);")

def mapping_for(source, code, observations):
    """Read declaration order in NewLang and the observed C return carrier."""
    names = {label: dict(re.findall(r"(\w+)\s*:\s*(\w+)", block))
             for label, block in STRUCT.findall(source)}
    types = dict(SOURCE_FUNCTION.findall(source))
    definitions = {symbol: (result, body)
                   for result, symbol, body in C_BODY.findall(code)}
    entry = re.search(r"\nint main\(void\)\n\{\n    (nl_fn_\d+)\(\);", code)[1]
    main = re.search(r"\bfn\s+main\(\)\s*->\s*unit\s*\{(.*)", source, re.S)[1]
    expected_calls = [s for s in re.findall(r"(?<!\w)(\w+)\(", main) if s in types]
    actual_calls = CALL.findall(definitions[entry][1])
    assert len(expected_calls) == len(actual_calls), (expected_calls, actual_calls)
    functions = {}
    for logical, symbol in zip(expected_calls, actual_calls):
        assert functions.setdefault(logical, symbol) == symbol
    c_records = {label: dict((member, typ) for typ, member in re.findall(r"(\w+)\s+(f\d+);", contents))
                 for contents, label in C_CARRIER.findall(code)}
    source_scalars = {"u8": "uint8_t", "byte": "uint8_t", "usize": "size_t",
                      "bool": "_Bool", "unit": "uint8_t"}
    fields = {}
    funcs = {}
    for o in observations:
        logical = o["fn"]
        funcs[logical] = symbol = functions[logical]
        assert symbol in definitions
        for path in o["fields"]:
            logical_type = types[logical]
            c_type = definitions[symbol][0]
            steps = []
            for component in path.split(".") if path else []:
                record = names[logical_type]
                index = list(record).index(component)
                right = "f" + str(index)
                next_c = c_records[c_type][right]
                logical_type = record[component]
                steps.append(component)
                assert fields.setdefault(".".join(steps), right) == right
                if logical_type in source_scalars:
                    assert next_c == source_scalars[logical_type]
                c_type = next_c
    return {"functions": funcs, "fields": fields}

def main(compiler, host, sanitizer):
    clang = host if "clang" in Path(host).name else shutil.which("clang")
    if not clang:
        raise RuntimeError("Clang is required for the frozen native observer")
    with TemporaryDirectory(prefix="p2177-frozen-native-") as directory:
        root = Path(directory)
        sources = root / "sources"
        sources.mkdir()
        bundle, _ = FROZEN["materialize"](sources)
        prepared = []
        mapping = {}
        for case in bundle["cases"]:
            row = case["id"]
            folder = root / row
            folder.mkdir()
            source = (sources / f"{row}.nl").read_text()
            code = emit(compiler, folder, source, True)
            if row in PRIOR_C:
                assert (len(code), hashlib.sha256(code).hexdigest()) == PRIOR_C[row]
            generated = folder / "candidate.c"
            generated.write_bytes(code)
            mapping[row] = mapping_for(source, code.decode(), case["observations"])
            prepared.append((row, folder, generated, case["observations"]))

        FROZEN["dump"](root / "preobservation-mapping.json", mapping)
        for row, folder, generated, observations in prepared:
            adapter, expected = FROZEN["make_adapter"](
                folder, generated, observations, mapping[row], clang)
            native(folder, host, sanitizer, generated.read_bytes(), "plain")
            # The adapter includes the unchanged candidate.c relative to this
            # directory. Only the adapter provides an observation entry point.
            native(folder, host, sanitizer, adapter.read_bytes(), "observed", expected)
            print(row, flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
