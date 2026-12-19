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


def descriptor(incoming=97, updated=97, sibling=213, old=11, changes=1, **values):
    return finish(changes, incoming=incoming, old=old, updated=updated,
                  sibling=sibling, old_again=old, **values)


def two_descriptors(initial, tags, admitted):
    return finish(2, incoming=admitted, outgoing=initial[0],
                  previous_ingress=initial[0], previous_egress=initial[1],
                  ingress_now=admitted, ingress_tag=tags[0],
                  egress_now=initial[0], egress_tag=tags[1])


ROWS = {
    "p1722": {
        "return-first-low": descriptor(incoming=41, updated=41),
        "return-first-high": descriptor(),
        "return-second-low": descriptor(incoming=41, updated=41),
        "return-second-high": descriptor(),
        "tail-second": descriptor(),
        "duplicate-target-read": descriptor(sibling=97, **{"original.f1": 213}),
        "literal-replacement": descriptor(),
        "second-change": descriptor(sibling=97, changes=2, another=213),
        "unrelated-copy-replacement": descriptor(unrelated=97),
    },
    "p1726": {
        "early-0": descriptor(incoming=41, updated=41),
        "early-65472": descriptor(),
        "early-second-field": descriptor(),
        "early-duplicate-target-read": descriptor(sibling=97, **{"original.f1": 213}),
        "early-independent-literal": descriptor(),
    },
    "p1734": {
        "known-delegated-0": descriptor(incoming=41, updated=41),
        "known-delegated-65472": descriptor(),
        "second-field": descriptor(),
        "independent-actual": descriptor(),
        "independent-old": descriptor(),
        "independent-store": descriptor(),
        "second-change": descriptor(changes=2),
    },
    "p514": {
        "disjoint_root": finish(1, selected=7, old=4, after=0, sibling=9,
                                **{"q.f0": 7, "q.f1": 5}),
        "second_write": finish(2, selected=7, old=0, second=7, after=6, sibling=9),
        "wrong_field": finish(1, selected=7, old=9, after=0, sibling=7),
    },
    "p517": {
        "disjoint_root": finish(1, selected=108, former=1, now_left=37, sibling=211,
                                **{"other.f0": 108, "other.f1": 2}),
        "second_write": finish(2, selected=108, former=37, extra=108, now_left=1, sibling=211),
        "wrong_field": finish(1, selected=108, former=211, now_left=37, sibling=108),
    },
    "p521": {
        "direct_pair_true": finish(1, selected=108, former=37, after=108, sibling=211),
        "direct_pair_false": finish(1, selected=173, former=37, after=173, sibling=211),
    },
    "p630": {
        name: finish(1, chosen=83, prior=18, current=83, retained=209)
        for name in ("nested_arm", "two_locals")
    },
    "p651": {
        **{name: two_descriptors((14, 33), (181, 207), 72)
           for name in ("extra_arm_local", "two_if_unsupported")},
    },
    "p685": {
        "rich_body": finish(1, chosen=53, before=4, current=53, retained=9),
    },
    "p930": {
        **{name: (*finish(0, **{"primary.f0": 186, "primary.f1": 9,
                               "backup.f0": 72, "backup.f1": 224}), 1)
           for name in ("budget_true", "order_only")},
        "root_values_swapped": (*finish(0, **{"primary.f0": 72, "primary.f1": 224,
                                             "backup.f0": 186, "backup.f1": 9}), 1),
        "budget_false": (*finish(0, **{"queued.f0": 17, "queued.f1": 232,
                                       "reserve.f0": 64, "reserve.f1": 105}), 2),
    },
    "p2095": {
        "both-literal": decoder_leave(),
        "reversed": decoder_finish(),
        "before-if-write": decoder_leave(77, 1),
        "terminal-write": decoder_leave(77, 1),
        "same-field-twice": decoder_leave(),
        "second-read-missing": decoder_leave(),
        "reads-before-terminal-write": decoder_leave(77, 1),
        "reads-before-unsupported-tail": decoder_leave(),
        "registered-terminal-block": decoder_finish(),
        "comparison-terminal-block": decoder_finish(),
        "reads-transposed": decoder_leave(),
        "comparison-named-displaced": decoder_finish(),
        "comparison-separate-value": decoder_finish(39),
        "registered-named-displaced": decoder_finish(),
        "registered-separate-value": decoder_finish(39),
        **{f"{kind}-{form}": decoder_finish()
           for kind in ("registered", "comparison")
           for form in ("incoming-block", "loan-binding-block",
                        "arm-binding-block", "arm-result-block")},
        "unit-guard-registered": decoder_leave(),
        "unit-guard-inline": decoder_leave(),
    },
    "p2103": {
        "different-original": parcel_finish(**{"other.f0": 57, "other.f1": 218}),
        "two-reads": parcel_finish(),
        "read-inside-loan": parcel_finish(),
        "read-after-loan": parcel_finish(),
        "read-through-block": parcel_finish(),
        "two-writes": parcel_finish(old=132, changes=2),
        "terminal-tail": parcel_finish(),
        "unit-outer-write": parcel_finish(),
    },
    "p2106": {
        "literal-available": tag_finish(),
        "addition-width": leave(0, **{"tag.f0": 41, "tag.f1": 207}),
        "extra-change": tag_finish(old=146, changes=2),
        "unit-outer-write": tag_finish(),
    },
    "p508": {
        "field_roots": finish(0, selected=7, copied=7, **{
            "p.f0": 7, "p.f1": 9, "q.f0": 8, "q.f1": 9,
        }),
        "renamed_true": finish(0, equal=1, selected=7, copied=7),
    },
    "p626": {"fits_true": finish(0, fits=1, choice=42, observed=42)},
    "p701": {"richer_if": finish(2, got=86, old=3, seen=86, **{
        "dst.f0": 86, "dst.f1": 4,
    })},
    "p1152": {
        "80-known-condition": finish(1, old=66, updated=137, sibling=192, old_copy=66),
        "82-different-child-control": finish(1, result=14, copied=14, decision=1,
                                             old=66, updated=137, sibling=192, old_copy=66),
    },
    "p1158": {
        "80-known-return-control": leave(0, **{"original.f0": 83, "original.f1": 151}),
        "82-extra-return-control": finish(1, result=16, copied=16, decision=0,
                                          old=109, updated=182, sibling=37, old_copy=109),
    },
    "p1169": {
        "81-existing-return-control": leave(0, **{"original.f0": 83, "original.f1": 151}),
    },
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
    **{(group, name): ("usize(65472)", "usize(0)", descriptor(incoming=41))
       for group, names in (
           ("p1722", ("literal-replacement",)),
           ("p1726", ("early-independent-literal",)),
           ("p1734", ("independent-actual", "independent-store")),
       ) for name in names},
    ("p1722", "unrelated-copy-replacement"): (
        "unrelated = u8(97)", "unrelated = u8(65)", descriptor(updated=65, unrelated=65)),
    ("p1734", "independent-old"): (
        "mode: u8(11)", "mode: u8(15)", descriptor()),
    **{("p2095", name): ("usize(203)", "usize(205)", decoder_finish())
       for name in ("unit-guard-registered", "unit-guard-inline",
                    "reads-before-unsupported-tail")},
    **{("p2095", name): ("usize(205)", "usize(203)", decoder_leave())
       for name in ("registered-terminal-block", "comparison-terminal-block")},
    ("p508", "field_roots"): ("let b=usize(2)", "let b=usize(3)",
                              finish(0, selected=8, copied=8, **{
                                  "p.f0": 7, "p.f1": 9, "q.f0": 8, "q.f1": 9,
                              })),
    ("p701", "richer_if"): ("usize(1)<usize(2)", "usize(2)<usize(1)",
                            finish(2, got=7, old=3, seen=7,
                                   **{"dst.f0": 7, "dst.f1": 4})),
    ("p2103", "unit-outer-write"): ("extent = usize(276)", "extent = usize(274)",
                                   leave(0, **{"parcel.f0": 57, "parcel.f1": 218})),
    ("p2103", "terminal-tail"): ("extent = usize(276)", "extent = usize(274)",
                                leave(0, **{"parcel.f0": 57, "parcel.f1": 218})),
    ("p2106", "unit-outer-write"): ("input_end = usize(146)", "input_end = usize(144)",
                                   leave(0, **{"tag.f0": 41, "tag.f1": 207})),
    ("p1152", "82-different-child-control"): (
        "copied < usize(15)", "copied < usize(14)",
        finish(1, result=14, copied=14, decision=0, old=192, updated=66, sibling=23, old_copy=192)),
    ("p1158", "82-extra-return-control"): (
        "copied < usize(16)", "copied < usize(17)",
        leave(0, result=16, copied=16, decision=1, **{"original.f0": 37, "original.f1": 109})),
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
