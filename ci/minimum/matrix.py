"""Generate a reviewable plan and check its finite projections independently."""
from collections import defaultdict
import csv
from itertools import combinations, product
import json
from pathlib import Path

from examples import cases
from writers import CASES

HERE = Path(__file__).resolve().parent
# strength, factor names in order, representative values per factor
DOMAINS = {
    "borrow": (3, "owner loan join", "local heap", "read write", "if match"),
    "loop": (3, "proof update exit", "strict weak", "up down", "break return"),
    "edge": (2, "sign bits op", "u i", "8 64", "add sub"),
    "reject": (2, "cause output",
               "wrong-break wrong-continue live-ref-carry wrong-mode wrong-type escaping-ref stale-pointer",
               "check stdout existing absent"),
    "api": (2, "boundary outcome",
            "source lexer diagnostic type value domain transition loan", "valid invalid"),
    "rollback": (2, "object failure", "copy resource", "registration check"),
    "publish": (2, "body failure", "helper sequential", "check existing absent"),
    "capture": (2, "changes observation", "six nine", "originals closed-loans"),
    "capture-native": (2, "allocation observation", "failed complete", "changes releases"),
    "handoff": (2, "recipient names", "retain release", "original renamed"),
    "custody": (2, "phase outcome", "adopt extract discharge", "valid invalid"),
    "copy-join": (2, "shape observation", "product sum", "selected original"),
    "payload": (2, "arm observation", "empty ready cached", "old installed"),
    "displaced": (2, "field call", "first second", "first second"),
    "coordinate": (2, "operation outcome", "comparison offset residue", "valid invalid"),
    "divrem": (2, "operation narrowing", "divide remainder", "proved unproved"),
    "bounds": (2, "projection outcome", "element subspan", "valid invalid"),
    "carry": (2, "state outcome", "proof place", "valid invalid"),
}


def project(group, values):
    strength, names, *axes = DOMAINS[group]
    if len(values) != len(axes) or any(v not in a.split() for v, a in zip(values, axes)):
        raise ValueError((group, values))
    point = [f"{key}={v}" for key, v in zip(names.split(), values, strict=True)]
    return {group + ":" + ",".join(c) for c in combinations(point, strength)}


# These looked only at the C17 route for one compiler-known type, removed by #2476.
RETIRED = {"p1217_source.unit", "p990_new_native.integration", "two_heap_source.integration"}
# The programs of a removed test and their expected refusals or values are in its successors (#2567, #2596).
KEPT = tuple(f"p2596_kept_{part}.integration" for part in range(4))
SUCCESSOR = {"u8_call_checked_c.integration": ("p2567_values.integration",),
             "p534_array_native.integration": ("p2596_ordinary.integration",),
             **dict.fromkeys(("p514_composition_native.integration", "p605_arithmetic_comparison.integration",
                              "p1117_native.integration", "p1123_01-stutter-less_oom.unit",
                              "p1146_native.integration", "p1387_native.integration",
                              "p1387_owned_nine.unit", "p1387_owned_six.unit", "p1549_negative.unit",
                              "p1643_receipt-failures.unit", "p1654_custody_rollback.unit",
                              "p1699_guarded_product_native.integration", "p1738_guarded_scoped_helper_rollback.unit",
                              "p1878_address_data.integration", "p1984_callee_field_copy.integration",
                              "p1975_named_computed_writer.integration",
                              "p2175_ordinary_if_edges_owned.unit"), KEPT)}


def history(archive=None):
    with (HERE / "history.tsv").open() as stream:
        entries = list(csv.DictReader(stream, delimiter="\t"))
    heads = {e["head"] for e in entries}
    if len(heads) != len(entries) or len(heads) != 46:
        raise ValueError("expected 46 distinct historical HEADs")
    if archive:
        raw = json.loads(Path(archive).read_text())
        hits = {(sha, cfg, name) for sha, tests in raw.items()
                for name, results in tests.items() for cfg, outcome in results
                if outcome not in {"Timeout", "Not Run"}}
        if heads != {h for h, _, _ in hits}:
            raise ValueError("historic population differs")
        for e in entries:
            if (e["head"], e["config"], e["test"]) not in hits:
                raise ValueError(e)
    return entries


def plan():
    rows = defaultdict(set)
    reasons = defaultdict(set)

    def add(name, reason, atoms, cfg="GCC"):
        for successor in SUCCESSOR.get(name, (name,)):
            rows[cfg, successor].update(atoms)
            reasons[cfg, successor].add(reason)

    for name, _, code in cases():
        first = name.split("-")[0]
        group = {"local": "borrow", "heap": "borrow", "weak": "loop", "strict": "loop",
                 "u": "edge", "i": "edge"}.get(first, "reject")
        atoms = (set().union(*(project(group, [name, mode]) for mode in DOMAINS[group][-1].split()))
                 if group == "reject" else project(group, name.split("-")))
        add("example/" + name, code or "CHECK / identical C17 / native O0 & O2", atoms)

    def crossing(group, assignments, reason, cfg="GCC"):
        for value, name in assignments.items():
            atoms = set().union(*(project(group, [value, v]) for v in DOMAINS[group][-1].split()))
            add(name, reason, atoms, cfg)

    crossing("api", {"source": "source.unit", "lexer": "lexer.unit",
                     "diagnostic": "diagnostics.unit",
                     **{n: f"semantic_{n}.unit" for n in ("domain", "transition", "loan", "type")},
                     "value": "semantic_value_use.unit"}, "public API contract and rejection")
    crossing("rollback", {"copy": "p2119_nominal_rollback.unit",
                          "resource": "p2391_two_resources_rollback.unit"}, "restore context and retry")
    crossing("publish", {"helper": "p2596_ordinary.integration"},
             "helper OOM: preserve output and detect cleanup leak", "ASan")
    crossing("publish", {"sequential": "p2596_ordinary.integration"},
             "sequential writer OOM: preserve previous/absent output")
    crossing("carry", {"proof": "p2430_carried_proof.integration",
                       "place": "p2437_loop_places.integration"}, "preserve or invalidate facts at back edge")

    crossing("capture", {"six": "p1387_owned_six.unit", "nine": "p1387_owned_nine.unit"},
             "captured originals survive nested matches and all leaf loan scopes close")
    crossing("copy-join", {"product": "p2167_copy_product_join.integration",
                           "sum": "p2327_copy_sum_transport.integration"},
             "native value selected at join and retained Copy value")

    def rectangle(group, name, reason):
        _, _, first, _ = DOMAINS[group]
        crossing(group, {value: name for value in first.split()}, reason)

    rectangle("capture-native", "p1387_native.integration",
              "compare checked capture identities, writes and releases with native observations")
    rectangle("handoff", "p2476_specialized_programs.integration",
              "both recipient decisions remain valid after renaming")
    rectangle("custody", "p2533_owner_sums_places.integration",
              "reject duplicate use, invalid recovery and missing release")
    rectangle("payload", "p2327_copy_sum_transport.integration",
              "old tag and payload survive subsequent whole replacement")
    rectangle("displaced", "p2567_values.integration",
              "observe replaced field and sibling across two calls for either field order")
    rectangle("coordinate", "p1878_address_data.integration",
              "address coordinates preserve units and arithmetic bounds")
    rectangle("divrem", "p2399_integer_divrem_result_ranges.integration",
              "narrow only within proved quotient and remainder bounds")
    rectangle("bounds", "p2338_fixed_array_spans.integration",
              "distinguish access from a subspan at the array endpoint")
    for config in ("GCC", "ASan"):
        add("example-suite/corpus", "all tracked .nl inputs: exit and first diagnostic only",
            {"cli:tracked-inputs"}, config)

    # Nothing else would notice a summary that promises too much: a call does not open the body (#2596).
    for part in range(4):
        add(f"p2596_audit_inputs_{part}.integration",
            "all tracked .nl inputs: each summary against the body, at each call", {f"cli:summaries-{part}"})
    add("p2596_effects.integration", "refuse each caller that a forgotten effect, relation or premise makes wrong",
        {"cli:summary-effects"})
    add("p2596_effects_wide.integration", "the same, where only the wide search gives the summary",
        {"cli:summary-effects-wide"})
    add("p2596_ways.integration", "what the check accepts becomes C, whichever way comes first", {"cli:summary-ways"})

    for name, reason in CASES.items():
        add("example-suite/" + name, reason, {"training:" + name})

    for cfg, name, fault in (
        ("GCC", "p1088_provenance_test.unit", "foreign-state"),
        ("ASan", "p1123_01-stutter-less_oom.unit", "CLI-memory"),
        ("GCC", "p1088_break_add_oom.unit", "clobber"),
        ("GCC", "p1699_guarded_product_native.integration", "empty-interval"),
        ("GCC", "p2316_pointer_storage_lifetime.integration", "expired-place"),
        ("ASan", "p1738_guarded_scoped_helper_rollback.unit", "cleanup"),
    ):
        add(name, "previous fault replay", {"fault:" + fault}, cfg)

    for number, name, reason in (
        (12, "p1643_receipt-failures.unit", "receipt allocation failure"),
        (32, "parser_limits.unit", "parser size boundary"),
        (43, "p1654_custody_rollback.unit", "custody transfer allocation failure"),
        (31, "p1984_callee_field_copy.integration", "field copy emission"),
        (38, "p2029_post_write_octet.integration", "read after write"),
    ):
        add(name, reason, {f"C-round2:{number}"})

    add("semantic_failure.unit", "parameter limit + 1 must return RESOURCE_LIMIT without mutation",
        {"training:parameter-limit"})

    for e in history():
        independent, retired = e["test"].startswith("r"), e["test"] in RETIRED
        add(e["test"], "historical R enrollment only" if independent else
            "historical failure, retired with its route" if retired else "historical failure",
            {"head:" + e["head"]}, "archive" if independent or retired else e["config"])

    expected = set().union(*(project(group, point) for group, (_, _, *axes) in DOMAINS.items()
                             for point in product(*(a.split() for a in axes))))
    missing = expected - set.union(*rows.values())
    if missing:
        raise ValueError(sorted(missing))
    for key, atoms in rows.items():
        if not atoms or not all(reasons[key]):
            raise ValueError(f"missing coverage or reason: {key}")
    return [(cfg, name, " ".join(sorted(rows[cfg, name])), " / ".join(sorted(reasons[cfg, name])))
            for cfg, name in sorted(rows)]


def inventory(write=False):
    rows = plan()
    path = HERE / "candidate.tsv"
    content = "config\ttest\tcoverage\treason\n" + "".join("\t".join(row) + "\n" for row in rows)
    if write:
        path.write_text(content)
    if path.read_text() != content:
        raise ValueError("candidate.tsv differs from plan")
    return rows


if __name__ == "__main__":
    import argparse
    from collections import Counter
    parser = argparse.ArgumentParser()
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--archive", type=Path)
    args = parser.parse_args()
    history(args.archive)
    rows = inventory(args.write)
    print(Counter(r[0] for r in rows), Counter(a.split(":")[0] for r in rows for a in r[2].split()))
