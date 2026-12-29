"""Execute the Domain controls fixed by Track F before execution."""

import base64
import gzip
import hashlib
import os
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

from holding import INPUTS, SENTINEL, TRACE, run


def substitute(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def native(compiler, hosts, folder, name, text, traces):
    source = folder / f"{name}.pank"
    generated = folder / f"{name}.c"
    source.write_text(text)
    assert not run(compiler, "--check", source).stderr
    assert not run(compiler, "--emit-c17-to", generated, source).stderr
    data = generated.read_bytes()
    packed = base64.b64encode(gzip.compress(data, mtime=0)).decode("ascii")
    print(f"F_SOURCE {name} {hashlib.sha256(source.read_bytes()).hexdigest()}", flush=True)
    print(f"F_C17_GZIP {name} {hashlib.sha256(data).hexdigest()} {packed}", flush=True)
    for host in hosts:
        binary = folder / name
        run(host, "-std=c17", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
            generated, TRACE, "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
        for failure, expected in enumerate(traces):
            result = run(binary, env=dict(os.environ, P2507_FAIL=str(failure)))
            assert not result.stderr and result.stdout.split() == expected.encode().split(), result
            trace = " ".join(result.stdout.decode().split())
            print(f"F_NATIVE {name} {host} allocation-failure={failure} {trace}", flush=True)


def reject(compiler, folder, name, text, expected, stage="candidate"):
    source = folder / f"{name}.pank"
    generated = folder / f"{name}.c"
    source.write_text(text)
    generated.write_bytes(SENTINEL)
    codes = []
    for label, args in (("CHECK", ["--check"]), ("C17", ["--emit-c17-to", generated])):
        result = run(compiler, *args, source, expected=3)
        first = result.stderr.decode().splitlines()[0]
        code = re.search(r"error\([^)]*\)\[([^]]+)\]", first).group(1)
        assert not result.stdout and code == expected, result
        assert generated.read_bytes() == SENTINEL
        print(f"F_REJECT {stage} {name} {label} {first} output=preserved", flush=True)
        codes.append(code)
    return tuple(codes)


def main(compiler, baseline, *hosts):
    returning = (INPUTS / "permit-returns.pank").read_text()
    alone = (INPUTS / "sealed_carry.pank").read_text()
    separate = substitute(returning, "            let life = lifetime_domain();",
                          "            let spare = lifetime_domain();\n"
                          "            let life = lifetime_domain();")
    separate = substitute(separate, "initialize(slot, u8(1), stable) };",
                          "initialize(slot, u8(1), stable) };\n"
                          "            finish_permit(Permit::Ready(spare));")
    wrong_domain = substitute(separate, "Permit::Ready(spare)", "Permit::Ready(SWAP)")
    wrong_domain = substitute(wrong_domain, "Permit::Ready(life)", "Permit::Ready(spare)")
    wrong_domain = substitute(wrong_domain, "Permit::Ready(SWAP)", "Permit::Ready(life)")

    definition = returning.split("fn main()", 1)[0]
    absent = definition + "fn main() -> unit { finish_permit(Permit::Absent) }\n"
    omitted = substitute(absent, "finalize_domain(scope); ", "")
    multi = substitute(absent, "t: Permit", "t: Permit, marker: bool")
    multi = substitute(multi, "Permit::Absent)", "Permit::Absent, true)")
    nonunit = substitute(definition, "-> unit", "-> u8").replace("return unit", "return u8(1)")
    nonunit += "fn main() -> unit { assert(finish_permit(Permit::Absent) == u8(1)); }\n"

    corresponding = (INPUTS / "corresponding.nl").read_text()
    left = "let owner_a = Owner { original: pointer, capacity: a, life: life };"
    right = "let owner_b = Owner { original: pointer_b, capacity: b, life: life_b };"
    swapped_backing = substitute(corresponding, left, left.replace("capacity: a", "capacity: b"))
    swapped_backing = substitute(swapped_backing, right, right.replace("capacity: b", "capacity: a"))
    swapped_domain = substitute(corresponding, left, left.replace("life: life ", "life: life_b "))
    swapped_domain = substitute(swapped_domain, right, right.replace("life: life_b ", "life: life "))

    with TemporaryDirectory(prefix="f-cycle25-domain-") as temp:
        folder = Path(temp)
        native(compiler, hosts, folder, "sealed-carry", alone, ("",))
        native(compiler, hosts, folder, "permit-returns", returning, ("A1:1 F1", "N1:1"))
        native(compiler, hosts, folder, "separate-domain", separate, ("A1:1 F1", "N1:1"))
        for name, code in (("permit-live-root", "P3-GOVERNED-ROOTS-LIVE"),
                           ("permit-live-loan", "P3-REF-CONFLICT")):
            reject(compiler, folder, name, (INPUTS / f"{name}.pank").read_text(), code)
        reject(compiler, folder, "early-live-domain", wrong_domain, "P3-GOVERNED-ROOTS-LIVE")
        reject(compiler, folder, "unselected-missing-end", omitted, "P5-SCOPE-OBLIGATION")
        for name, text, code in (
            ("holding-other-domain", swapped_domain, "P193-CALL-DOMAIN"),
            ("holding-other-allocation", swapped_backing, "P193-CALL-BACKING"),
            ("multiple-arguments", multi, "P8-SIGNATURE-PRECISION"),
            ("non-unit-result", nonunit, "P8-SIGNATURE-PRECISION"),
        ):
            previous = reject(baseline, folder, name, text, code, stage="baseline")
            current = reject(compiler, folder, name, text, code)
            assert current == previous, (name, previous, current)


if __name__ == "__main__":
    main(*sys.argv[1:])
