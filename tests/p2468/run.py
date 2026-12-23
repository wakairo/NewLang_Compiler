"""Check consuming sum moves, original Domain custody and allocation traces."""

import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACE = HERE.parent / "p2429" / "trace.c"


def native(directory, compiler, host, sanitizer, source):
    success = SUPPORT["success"]
    assert not success(compiler, "--check", source)
    emitted = success(compiler, source)
    output = directory / f"{source.stem}.c"
    assert not success(compiler, "--emit-c17-to", output, source)
    assert output.read_bytes() == emitted
    flags = []
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"))
    for opt in ("-O0", "-O2"):
        binary = directory / f"{source.stem}{opt}"
        # Preserve the allocator observer even when the host can elide a pair.
        success(host, *SUPPORT["STRICT"], *flags, opt, "-fno-builtin-malloc",
                "-fno-builtin-free", output, TRACE, "-Wl,--wrap=malloc,--wrap=free",
                "-o", binary)
        for fail, expected in ((0, [b"A1", b"F1"]), (1, [b"N1"])):
            env = dict(os.environ, P2429_FAIL=str(fail), P2429_LATER="0")
            result = subprocess.run([binary], capture_output=True, env=env, timeout=30)
            assert result.returncode == 0 and not result.stderr, result
            assert result.stdout.split() == expected, (source, opt, fail, result)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2468-") as temp:
        work = Path(temp)
        trial = HERE / "trial.nl"
        domain = HERE / "domain.nl"
        ticket = HERE / "ticket.nl"
        borrowed = HERE / "borrowed.nl"
        native(work, compiler, host, sanitizer, trial)
        native(work, compiler, host, sanitizer, domain)
        native(work, compiler, host, sanitizer, ticket)
        native(work, compiler, host, sanitizer, borrowed)
        original = trial.read_text()
        renamed = original.replace("result", "planted").replace("relocated", "transported")
        renamed = renamed.replace("    let planted", "    let marker = u8(47);\n    let planted")
        renamed = renamed.replace("None => { unit }", "None => { assert(marker == u8(47)) }")
        varied = work / "renamed-trial.nl"
        varied.write_text(renamed)
        native(work, compiler, host, sanitizer, varied)
        relay = work / "named-ticket.nl"
        relay.write_text(ticket.read_text().replace("    ticket\n}",
                         "    let original = ticket;\n    return original;\n}"))
        native(work, compiler, host, sanitizer, relay)

        def reject(name, source, code):
            path = work / f"{name}.nl"
            path.write_text(source)
            directory = work / name
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, code)

        reject("consumed-trial", original.replace("None => { unit }",
               "None => { let again = relocated; unit }"), "P3-USE-AFTER-CONSUME")
        reject("consume-during-borrow", borrowed.read_text().replace(
               "match loaned", "let premature = moved;\n                match loaned"),
               "P3-REF-CONFLICT")
        reject("discard-domain", """sum Ticket { Held(LifetimeDomain), }
fn main() -> unit {
    let original = lifetime_domain();
    let ticket = Ticket::Held(original);
    match ticket { Held(_) => { unit }, }
}
""", "P6-PAYLOAD-DISCARD")


if __name__ == "__main__":
    main(*sys.argv[1:])
