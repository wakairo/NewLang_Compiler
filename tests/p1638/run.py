"""Check the C17 scope of a quantity IF with one source Return arm."""

import hashlib
from pathlib import Path
import runpy
import sys
import tempfile


EXPECTED_SOURCE = "a759077a0fbd4bfe316219162de0b51b34c067d0439f9dfaff383d3ce5f33c48"
SCOPE_SOURCE = "3eb41468d5a3adad6d98571cb2ed1138e73584704ae955d63c131ed8dba3af79"
current = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                             "p2186" / "current_native.py"))["observe"]



def main():
    cli, evidence_arg, mode, *sources = sys.argv[1:]
    root = Path(evidence_arg)
    root.mkdir(parents=True, exist_ok=True)
    raw = Path(tempfile.mkdtemp(dir=root))
    print(f"evidence={raw}", flush=True)

    if mode == "early-return":
        (source,) = map(Path, sources)
        assert hashlib.sha256(source.read_bytes()).hexdigest() == EXPECTED_SOURCE
        current(cli, raw, source, {"first": 12, "second": 5}, returns=1)
    elif mode == "scope":
        rejected, normal = map(Path, sources)
        source_bytes = rejected.read_bytes()
        assert hashlib.sha256(source_bytes).hexdigest() == SCOPE_SOURCE
        assert normal.read_bytes() == source_bytes.replace(
            b"        return quotient;\n", b"        quotient\n", 1
        )
        current(cli, raw, rejected, {"first": 12, "second": 5}, returns=1)
        control = raw / "normal-if"
        control.mkdir()
        current(cli, control, normal, {"first": 12, "second": 5})
    else:
        raise ValueError(f"unknown mode: {mode}")


if __name__ == "__main__":
    main()
