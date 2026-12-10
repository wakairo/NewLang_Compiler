"""Current native observations for historical ordinary IF coverage refusals."""

from pathlib import Path
import runpy


positive = runpy.run_path(str(Path(__file__).with_name("run.py")))["positive"]


def finish(changes, **values):
    return changes, 0, values, False


def leave(changes, **values):
    return changes, 1, values, True


def decoder_finish(old=62):
    return finish(1, displaced=old, current=173, sibling=211)


def decoder_leave(old=62, changes=0):
    return leave(changes, **{"destination.f0": old, "destination.f1": 211})


def parcel_finish(old=57, changes=1, **values):
    return finish(changes, displaced=old, current=132, sibling=218, **values)


def tag_finish(old=41, changes=1):
    return finish(changes, displaced=old, current=146, sibling=207)


ROWS = {
    "p2095": {
        "both-literal": decoder_leave(),
        "reversed": decoder_finish(),
        "before-if-write": decoder_leave(77, 1),
        "terminal-write": decoder_leave(77, 1),
        "same-field-twice": decoder_leave(),
        "second-read-missing": decoder_leave(),
        "reads-before-terminal-write": decoder_leave(77, 1),
        "reads-transposed": decoder_leave(),
        "comparison-named-displaced": decoder_finish(),
        "comparison-separate-value": decoder_finish(39),
        "registered-named-displaced": decoder_finish(),
        "registered-separate-value": decoder_finish(39),
    },
    "p2103": {
        "different-original": parcel_finish(**{"other.f0": 57, "other.f1": 218}),
        "two-reads": parcel_finish(),
        "read-inside-loan": parcel_finish(),
        "read-after-loan": parcel_finish(),
        "two-writes": parcel_finish(old=132, changes=2),
        "unit-outer-write": parcel_finish(),
    },
    "p2106": {
        "literal-available": tag_finish(),
        "addition-width": leave(0, **{"tag.f0": 41, "tag.f1": 207}),
        "extra-change": tag_finish(old=146, changes=2),
        "unit-outer-write": tag_finish(),
    },
    "p508": {"field_roots": finish(0, selected=7, copied=7, **{
        "p.f0": 7, "p.f1": 9, "q.f0": 8, "q.f1": 9,
    })},
    "p701": {"richer_if": finish(2, got=86, old=3, seen=86, **{
        "dst.f0": 86, "dst.f1": 4,
    })},
    "p817": {
        "pump_true": leave(1, **{
            "active.f0": 73, "active.f1": 198, "archive.f0": 17, "archive.f1": 211,
        }),
        "pump_false": finish(2, previous=43, current=126, archived=211,
                             sibling=198, saved=126, stable=17),
        "charge_true": leave(2, **{
            "running.f0": 181, "running.f1": 97, "audit.f0": 54, "audit.f1": 220,
        }),
        "charge_false": finish(3, old=54, current=148, final_old=220,
                               untouched=181, saved=54, final=148),
    },
}

WRAPPER_CASES = frozenset({
    "explicit_unit_tail", "extra_statement", "extra_after",
    "two_calls", "binding_wrapper", "nested_call",
})


def wrapper_finish(value, changes, returns):
    return changes, returns, {
        "before": 53, "identifier": 174, "current": value, "unchanged": 174,
        "ledger_old": 26, "recorded": value,
    }, False


OTHER_BRANCH = {
    ("p508", "field_roots"): ("let b=usize(2)", "let b=usize(3)",
                              finish(0, selected=8, copied=8, **{
                                  "p.f0": 7, "p.f1": 9, "q.f0": 8, "q.f1": 9,
                              })),
    ("p701", "richer_if"): ("usize(1)<usize(2)", "usize(2)<usize(1)",
                            finish(2, got=7, old=3, seen=7,
                                   **{"dst.f0": 7, "dst.f1": 4})),
    ("p2103", "unit-outer-write"): ("extent = usize(276)", "extent = usize(274)",
                                   leave(0, **{"parcel.f0": 57, "parcel.f1": 218})),
    ("p2106", "unit-outer-write"): ("input_end = usize(146)", "input_end = usize(144)",
                                   leave(0, **{"tag.f0": 41, "tag.f1": 207})),
}


def observe(group, source, folder, compiler, host, sanitizer):
    """Run the fixed source with explicit value, Return and write oracles."""
    name = source.stem
    other = OTHER_BRANCH.get((group, name))
    if group == "p728" and name in WRAPPER_CASES:
        calls = 2 if name == "two_calls" else 1
        expected = wrapper_finish(106, calls + 1, 0)
        other = ("measured=usize(12)", "measured=usize(4)",
                 wrapper_finish(53, 1, calls))
    else:
        expected = ROWS.get(group, {}).get(name)
    if expected is None:
        return False

    text = source.read_text()
    positive(folder / f"current-{name}", compiler, host, sanitizer, text, *expected)
    if other is not None:
        old, new, predicted = other
        assert text.count(old) == 1, (source, old)
        positive(folder / f"current-{name}-other", compiler, host, sanitizer,
                 text.replace(old, new), *predicted)
    print(f"{group}/{name} CHECK/named/C17/strict native current coverage PASS", flush=True)
    return True
