"""Frozen ordinary receiver reports and adjacent rejection cases."""

from dataclasses import dataclass


ORIGINS = {"current": "current", "displaced": "prior", "sibling": "neighbor"}
REPORT = ("    let wire = if (remembered) { payload } else { u8(11) };\n"
          "    let reported = wire;\n")
SELECTOR_REFUSAL = (3, 3, "P3-UNKNOWN-CALLEE")


@dataclass(frozen=True)
class Case:
    profile: str = "inline-late"
    count: int = 3
    index: int = 0
    origin: str = "current"
    op: str = "less"
    old_fallback: bool = True
    first_alias: bool = False
    second_alias: bool = False
    repeat: bool = False

    def source(self, retained):
        order = "mode: u8, marker: u8" if self.index == 0 else "marker: u8, mode: u8"
        initial = (42, 83)[self.index]
        original = f"    let receiver = ReceiverMode{{mode: u8({initial}), marker: u8(203)}};\n"
        early, late = (original, "") if self.profile == "direct-early" else ("", original)
        if self.profile.startswith("direct-"):
            count = f"    let units = usize({self.count});\n"
        else:
            key = 1 if self.count == 3 else 4
            count = (f"    let kind = usize({key});\n"
                     "    let units = if (kind < usize(2)) { usize(3) } else { usize(5) };\n")

        setter = ""
        write = "replace(permit, proposed)"
        if self.profile == "named-late":
            setter = ("fn install_mode(place: ref<write,u8>, proposed: u8) -> u8 {\n"
                      "    let previous = replace(place, proposed);\n"
                      "    previous\n}\n\n")
            write = "install_mode(permit, proposed)"

        actual = ORIGINS[self.origin]
        before_read = ""
        if self.first_alias:
            before_read = f"    let incoming = {actual};\n"
            actual = "incoming"

        compare = "< usize(150)" if self.op == "less" else "== usize(144)"
        saved_decision = "    let remembered = eligible;\n" if retained else ""
        otherwise = "u8(11)"
        if retained:
            otherwise = "prior" if self.old_fallback else "u8(119)"

        callee = "inspect_mode" if self.repeat else "encode_mode"
        encoder = ""
        if not self.repeat:
            encoder = ("fn encode_mode(value: u8) -> u8 {\n"
                       "    let encoded = value;\n"
                       "    encoded\n}\n\n")
        outgoing = "    let outgoing = selected;\n" if self.second_alias else ""
        supplied = "outgoing" if self.second_alias else "selected"
        report = REPORT if retained else ""

        return f"""struct ReceiverMode {{ {order} }}

fn mode_bytes(units: usize) -> usize {{
    if (units < usize(64)) {{ units * usize(48) }} else {{ usize(0) }}
}}

fn select_mode(bytes: usize) -> u8 {{
    if (bytes < usize(192)) {{ let fit = u8(bytes); fit }} else {{ u8(151) }}
}}

{setter}fn inspect_mode(value: u8) -> u8 {{
    let observed = value;
    observed
}}

{encoder}fn main() -> unit {{
{early}{count}    let bytes = mode_bytes(units);
    let proposed = select_mode(bytes);
{late}    let displaced = loan_write(receiver@mode) {{ |permit| {write} }};
    let current = receiver@mode;
    let neighbor = receiver@marker;
    let prior = displaced;
{before_read}    let observation = inspect_mode({actual});
    let saved = observation;
    let widened = usize(saved);
    let eligible = widened {compare};
{saved_decision}    let route = if (eligible) {{ saved }} else {{ {otherwise} }};
    let selected = route;
{outgoing}    let acknowledged = {callee}({supplied});
    let payload = acknowledged;
{report}    return unit;
}}
"""


@dataclass(frozen=True)
class Expected:
    current: int
    observed: int
    eligible: int
    selected: int
    reported: int


def cases():
    # These values are the frozen report oracles. The flat control always
    # delivers the report byte, even when the staged encoder used the old byte.
    profiles = (
        (Case(), Expected(144, 144, 1, 144, 144)),
        (Case(count=5, index=1, origin="sibling", first_alias=True, second_alias=True),
         Expected(151, 203, 0, 83, 11)),
        (Case(profile="named-late", index=1, op="equal", old_fallback=False, first_alias=True),
         Expected(144, 144, 1, 144, 144)),
        (Case(profile="named-late", count=5, origin="displaced", op="equal", old_fallback=False),
         Expected(151, 42, 0, 119, 11)),
        (Case(profile="direct-early", origin="displaced", repeat=True),
         Expected(144, 42, 1, 42, 42)),
        (Case(profile="direct-early", count=5, index=1, second_alias=True),
         Expected(151, 151, 0, 83, 11)),
        (Case(profile="direct-late", index=1, op="equal", first_alias=True, second_alias=True),
         Expected(144, 144, 1, 144, 144)),
        (Case(profile="direct-late", count=5, origin="sibling", op="equal", repeat=True),
         Expected(151, 203, 0, 42, 11)),
    )
    for case, expected in profiles:
        prefix = f"{case.profile}-{case.count}-index{case.index}-{case.origin}"
        old = (42, 83)[case.index]
        for form in ("report", "flat-reader"):
            retained = form == "report"
            selected = expected.selected if retained else expected.reported
            fallback_is_old = retained and case.old_fallback
            fallback = (old if fallback_is_old else 119) if retained else 11
            yield f"{prefix}-{form}", case.source(retained), dict(
                profile=case.profile, count=case.count, index=case.index,
                bytes=case.count * 48, input=expected.current, current=expected.current,
                displaced=old, sibling=203, origin=case.origin, op=case.op,
                eligible=expected.eligible, observed=expected.observed,
                first_alias=case.first_alias, second_alias=case.second_alias,
                repeat=case.repeat, fallback=fallback, fallback_is_old=fallback_is_old,
                form=form, selected=selected, returned=selected, reported=expected.reported,
            )


def refused():
    seed = Case().source(retained=True)
    changes = (
        ("unrelated-retained-bool", "let remembered = eligible;", "let remembered = false;",
         SELECTOR_REFUSAL),
        ("report-bypasses-retained-bool", "if (remembered)", "if (eligible)", SELECTOR_REFUSAL),
        ("report-bypasses-reader-result", "if (remembered) { payload }",
         "if (remembered) { selected }", SELECTOR_REFUSAL),
        ("report-fallback-is-sibling", "else { u8(11) };", "else { neighbor };", SELECTOR_REFUSAL),
        ("reader-bypasses-selected", "encode_mode(selected)", "encode_mode(saved)", SELECTOR_REFUSAL),
        ("same-byte-unrelated-encoder", "let encoded = value;", "let encoded = u8(144);",
         (0, 4, "V1-BACKEND-UNSUPPORTED")),
        ("weak-narrowing-guard", "bytes < usize(192)", "bytes < usize(257)",
         (3, 3, "NUMERIC-CONVERSION-PRECISION")),
        ("redundant-bool-copy", REPORT, "", SELECTOR_REFUSAL),
    )
    for name, original, substitution, verdict in changes:
        assert seed.count(original) == 1
        yield name, seed.replace(original, substitution), verdict
