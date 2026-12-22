"""Observe the same earlier allocation across both outcomes of a later trial."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory
from textwrap import indent


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
BEGIN_TRIAL = "            match try_allocate_one<Sample>()"
END_TRIAL = "            };\n            let before = loan_read"
BEGIN_SLOT = "            let ledger_slot"
BEGIN_DOMAIN = "            let ledger_domain"
BEGIN_RELEASE = "            let ledger_ended"


def cases(live, closed):
    prefix = live.split(BEGIN_SLOT, 1)[1].split(BEGIN_TRIAL, 1)[0]
    slot, start_root = (BEGIN_SLOT + prefix).split(BEGIN_DOMAIN, 1)
    start_root = BEGIN_DOMAIN + start_root
    trial = BEGIN_TRIAL + live.split(BEGIN_TRIAL, 1)[1].split(END_TRIAL, 1)[0] + "            };\n"
    observe_failure = trial.split("                None => {\n", 1)[1].split("                    unit\n", 1)[0]
    no_read = trial.replace(observe_failure, "")
    raw = live.replace(slot + start_root, "").replace(trial, no_read + slot + start_root)
    empty = live.replace(start_root, "").replace(trial, no_read + start_root)
    same_domain = live.replace("                    let sample_domain = lifetime_domain();\n", "")
    same_domain = same_domain.replace("                    finalize_domain(sample_domain);\n", "")
    same_domain = same_domain.replace("sample_domain", "ledger_domain")
    same_layout = live.replace("struct Sample { sample: u16, sequence: u8 }\n", "")
    for value in (13, 101):
        same_layout = same_layout.replace(
            f"Sample {{ sample: u16({value}), sequence: u8(6) }}",
            f"Ledger {{ count: usize({value}), signature: u16(777), flags: u8(6) }}",
        )
        same_layout = same_layout.replace(f"@sample == u16({value})", f"@count == usize({value})")
    same_layout = same_layout.replace("@sequence", "@flags").replace("<Sample>", "<Ledger>")
    release = BEGIN_RELEASE + live.split(BEGIN_RELEASE, 1)[1].split("            unit\n", 1)[0]
    freed = closed.replace(observe_failure, "").replace(indent(release, "        "), "")
    freed = freed.replace(BEGIN_TRIAL, release + BEGIN_TRIAL)
    changed = live.replace("                    let sample_ended", """                    let old_ledger = loan_read(ledger_domain) { |stable|
                        let ref = ref_from_ptr(write, ledger_alias, stable);
                        replace(ref, Ledger { count: usize(99), signature: u16(313), flags: u8(29) })
                    };
                    let sample_ended""")
    changed = changed.replace("assert(before@count == usize(11));", "assert(before@signature == u16(313));")
    return (
        ("live", live, 27, False, False, False),
        ("changed-prefix", changed, 27, False, False, False),
        ("raw", raw, 27, False, False, False),
        ("empty-slot", empty, 27, False, False, False),
        ("same-domain", same_domain, 27, False, False, False),
        ("same-layout", same_layout, 27, False, False, True),
        ("closed-first", closed, 11, True, False, False),
        ("closed-before-trial", freed, 11, True, True, False),
    ), (
        ("wrong-owner", same_layout.replace("deallocate(sample_owner, sample_raw)", "deallocate(ledger_owner, sample_raw)"),
         "P4-ALLOCATION-MISMATCH"),
        ("wrong-domain", live.replace("current_sample = loan_read(sample_domain)", "current_sample = loan_read(ledger_domain)"),
         "ALLOCATED-DOMAIN-MISMATCH"),
        ("lost-second", live.replace("                    deallocate(sample_owner, sample_raw);\n", ""),
         "P5-SCOPE-OBLIGATION"),
        ("divergent-prefix", live.replace(observe_failure, observe_failure + indent(release, "        ")),
         "P6-AVAILABILITY-JOIN"),
        ("already-closed", closed.replace("            };\n            unit", """            };
            let next_domain = lifetime_domain();
            let expired = loan_read(next_domain) { |stable|
                read(ref_from_ptr(read, ledger_alias, stable))
            };
            finalize_domain(next_domain);
            unit"""), "P3-STALE-POINTER"),
    )


def main(compiler, host, sanitizer):
    positives, negatives = cases((HERE / "retained-live.nl").read_text(),
                                 (HERE / "closed-first.nl").read_text())
    flags = list(SUPPORT["STRICT"])
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                  "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
    with TemporaryDirectory(prefix="p2356-retained-") as tmp:
        root = Path(tmp)
        for name, text, count, first, before_trial, same_layout in positives:
            directory = root / name
            directory.mkdir()
            source = root / f"{name}.nl"
            source.write_text(text)
            SUPPORT["native"](compiler, host, sanitizer, source, directory)
            exe = directory / "observe"
            for opt in ("-O0", "-O2"):
                SUPPORT["success"](
                    host, *flags, opt, "-I", directory,
                    f"-DLEDGER_COUNT={count}u", f"-DLEDGER_FIRST={int(first)}",
                    f"-DLEDGER_CLOSED_BEFORE_TRIAL={int(before_trial)}",
                    f"-DSAME_LAYOUT={int(same_layout)}",
                    HERE / "observe_retained.c", "-o", exe,
                )
                for fail_at in (1, 2, 0):
                    assert not SUPPORT["success"](exe, str(fail_at))
                print(f"{name} {opt}: allocation and release 1/0, 2/1, 2/2", flush=True)

        for name, text, diagnostic in negatives:
            directory = root / name
            directory.mkdir()
            source = root / f"{name}.nl"
            source.write_text(text)
            SUPPORT["reject"](compiler, source, directory, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
