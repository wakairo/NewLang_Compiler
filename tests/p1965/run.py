"""Native, variant, and refusal checks for one late-descriptor scoped write."""
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True

here = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(here / "p1957/run.py"))
native, run, state = (support[k] for k in ("native", "run", "state"))
observe = runpy.run_path(str(here / "p1718/run.py"))["observe"]


def verify(work, text, compiler, cc, sanitizer, prediction, verdict=None, *,
           named_writer=False):
    source = work / "input.nl"
    source.write_text(text)
    check_status, emit_status, tag = verdict or (0, 0, "")
    tag = f"[{tag}]".encode()
    check = run(work, "check", [compiler, "--check", source], check_status)
    emit = run(work, "emit", [compiler, source], emit_status)
    assert not check.stdout and (tag in check.stderr if check_status else not check.stderr)
    names = work / "named"
    names.mkdir()
    existing, absent = names / "existing.c", names / "absent.c"
    existing.write_bytes(b"/* prior complete C17 file */\n")
    before = state(existing)
    for output in (existing, absent):
        named = run(work, output.stem, [compiler, "--emit-c17-to", output, source], emit_status)
        assert not named.stdout and (tag in named.stderr if emit_status else not named.stderr)
    if emit_status:
        assert not emit.stdout and tag in emit.stderr
        assert list(names.iterdir()) == [existing] and state(existing) == before
        return
    assert not emit.stderr and emit.stdout == existing.read_bytes() == absent.read_bytes()
    assert set(names.iterdir()) == {existing, absent}
    if verdict:
        # No observation is modelled for a variant; the program itself runs.
        native(work, cc, sanitizer, existing, b"")
        return
    watched = work / "observed.c"
    index = str(prediction["index"]).encode()
    values = ("product", "incoming", "old_copy", "new_current", "unchanged_sibling")
    if named_writer:
        observe_named = runpy.run_path(str(here / "p1738/run.py"))["observe"]
        watched.write_bytes(observe_named(emit.stdout, index, late_descriptor=True))
    else:
        watched.write_bytes(observe(emit.stdout, index, prediction["early"]))
        values = ("count", *values)
    expected = (",".join(str(prediction[key]) for key in values) + "\n").encode()
    native(work, cc, sanitizer, existing, b"")
    native(work, cc, sanitizer, watched, expected)
    print(work.name, expected.decode().strip(), flush=True)


if __name__ == "__main__":
    from fixtures import controls, direct_counts, more_boundaries, named_control, variant_cases, positives

    cli, host, sanitizer = sys.argv[1:]
    for cases, positive in ((positives(), True), (controls(), True), (direct_counts(), True),
                            (variant_cases(), False), (more_boundaries(), False)):
        for name, text, output in cases:
            with TemporaryDirectory(prefix="p1965-") as tmp:
                work = Path(tmp) / name
                work.mkdir()
                verify(work, text, cli, host, sanitizer,
                       output if positive else None, None if positive else output)
    name, text, prediction = named_control()
    with TemporaryDirectory(prefix="p1965-") as tmp:
        work = Path(tmp) / name
        work.mkdir()
        verify(work, text, cli, host, sanitizer, prediction, named_writer=True)
