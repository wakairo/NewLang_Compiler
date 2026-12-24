"""Check responsibilities that leave a grant's arm, travel in a product or
through a function, and end with their own backing and Domain."""

from itertools import permutations
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
P2468 = runpy.run_path(str(HERE.parent / "p2468" / "run.py"))
SINGLE = {(0, False): "A1 F1", (1, False): "N1"}


def pair(released):
    return {(0, False): f"A1 A2 {released}", (1, False): "N1", (2, False): "A1 N2 F1"}


# element type, its initial value, the read of that value, its literal type
ELEMENTS = {
    "u8": ("u8(42)", "root", "u8"),
    "usize": ("usize(42)", "root", "usize"),
    "Plain": ("Plain { pad: u8(1), key: u16(42) }", "root@key", "u16"),
}


def carrier(element, order, intermediate):
    """The lease program for one element type and one field order."""
    initial, observed, literal = ELEMENTS[element]
    fields = {"place": f"ptr<{element}>", "owner": "Allocation", "life": "LifetimeDomain", "tag": "u8"}
    declared = ", ".join(f"{name}: {fields[name]}" for name in order)
    received = ", ".join(reversed(order))
    helper = "fn pass(lease: Lease) -> Lease { lease }\n" if intermediate else ""
    argument = "pass(pass(lease))" if intermediate else "lease"
    return f"""struct Lease {{ {declared} }}
struct Plain {{ pad: u8, key: u16 }}
{helper}fn close(lease: Lease) -> u8 {{
    let Lease {{ {received} }} = lease;
    let seen = loan_read(life) {{ |stable|
        let root = ref_from_ptr(read, place, stable);
        read({observed})
    }};
    assert(seen == {literal}(42));
    let empty = loan_exclusive_read(life) {{ |ending| destroy(place, ending) }};
    deallocate(owner, erase_slot<{element}>(empty));
    finalize_domain(life);
    tag
}}
fn main() -> unit {{
    match try_allocate_one<{element}>() {{
        None => {{ unit }},
        Some(grant) => {{
            let OneBacking {{ allocation, raw }} = grant;
            let slot = into_slot<{element}>(raw);
            let life = lifetime_domain();
            let place = loan_read(life) {{ |stable| initialize(slot, {initial}, stable) }};
            let lease = Lease {{ life: life, tag: u8(6), place: place, owner: allocation }};
            let tag = close({argument});
            assert(tag == u8(6));
        }},
    }}
}}
"""


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2479-") as temp:
        work = Path(temp)

        def native(source, scenarios):
            P2468["native"](work, compiler, host, sanitizer, source, scenarios)

        def accept(name, text, scenarios):
            path = work / f"{name}.nl"
            path.write_text(text)
            native(path, scenarios)

        def reject(name, text, code):
            path = work / f"{name}.nl"
            path.write_text(text)
            directory = work / name
            directory.mkdir()
            P2468["SUPPORT"]["reject"](compiler, path, directory, code)

        def changed(text, *edits):
            for old, new in edits:
                assert text.count(old) == 1, (old, text.count(old))
                text = text.replace(old, new)
            return text

        native(HERE / "grants.nl", pair("F2 F1"))
        native(HERE / "lease.nl", SINGLE)
        native(HERE / "shared.nl", pair("F1 F2"))

        orders = list(permutations(("place", "owner", "life", "tag")))
        for i, element in enumerate(ELEMENTS):
            for j, order in enumerate(orders[i::6]):
                accept(f"carrier-{element}-{j}", carrier(element, order, bool(j % 2)), SINGLE)

        grants = (HERE / "grants.nl").read_text()
        accept("bound-trial", changed(grants, (
            "    let left = match try_allocate_one<Node>() {",
            "    let trial = try_allocate_one<Node>();\n    let left = match trial {")), pair("F2 F1"))
        reject("kept-by-failure", changed(grants, (
            "            let OneBacking { allocation, raw } = left;\n"
            "            deallocate(allocation, raw);\n", "")), "P5-SCOPE-OBLIGATION")
        reject("grant-not-released", changed(grants, (
            "        deallocate(left_owner, erase_slot<Node>(left_empty));\n", "")),
            "P5-SCOPE-OBLIGATION")
        reject("other-domain-after-merge", changed(grants, (
            "        let seen = loan_read(life)",
            "        let other = lifetime_domain();\n        let seen = loan_read(other)")),
            "ALLOCATED-DOMAIN-MISMATCH")
        reject("mixed-backings", changed(grants, (
            "deallocate(right_owner,", "deallocate(left_owner,")), "P4-ALLOCATION-MISMATCH")
        reject("two-continuations", """fn main() -> unit {
    let first = match try_allocate_one<u8>() { None => { return unit; }, Some(grant) => { grant }, };
    let either = match try_allocate_one<u8>() { None => { first }, Some(grant) => { grant }, };
    let OneBacking { allocation, raw } = either;
    deallocate(allocation, raw)
}
""", "ALLOCATED-ORIGIN-JOIN-PRECISION")

        lease = (HERE / "lease.nl").read_text()
        reject("product-not-closed", changed(lease, ("close(relay(lease))", "u16(42)")),
               "P5-SCOPE-OBLIGATION")
        reject("product-twice", changed(lease, (
            "close(relay(lease))", "close(relay(lease));\n    let again = close(lease)")),
            "P3-USE-AFTER-CONSUME")
        reject("domain-first", changed(lease, (
            "    finalize_domain(life);\n", ""), (
            "    let empty = loan", "    finalize_domain(life);\n    let empty = loan")),
            "P3-GOVERNED-ROOTS-LIVE")
        # Holding the parts together never makes them parts of one backing.
        reject("other-domain-in-product", changed(lease, (
            "            Lease { place: place, owner: allocation, life: life }",
            "            let other = lifetime_domain();\n"
            "            Lease { place: place, owner: allocation, life: other }")),
            "P5-SCOPE-OBLIGATION")
        reject("other-domain-in-both", changed(lease, (
            "        Some(grant) => {", "        Some(grant) => {\n            let spare = lifetime_domain();"), (
            "struct Item", "struct Other { spare: LifetimeDomain, lease_life: LifetimeDomain }\nstruct Item"), (
            "            Lease { place: place, owner: allocation, life: life }",
            "            finalize_domain(life);\n"
            "            Lease { place: place, owner: allocation, life: spare }")),
            "P3-GOVERNED-ROOTS-LIVE")

        shared = (HERE / "shared.nl").read_text()
        unlink_first = "unlink(echo(life), a, owner)"
        reject("other-owner", changed(shared, (unlink_first, "unlink(life, a, allocation)")),
               "P4-ALLOCATION-MISMATCH")
        reject("released-node-read", changed(shared, (
            "ref_from_ptr(read, b, stable)", "ref_from_ptr(read, a, stable)")), "P3-STALE-POINTER")
        reject("released-link-read", changed(shared, (
            "        read(root@key)\n",
            "        let link = read(root@next);\n        match link {\n"
            "            None => { u32(9) },\n"
            "            Some(target) => { let old = ref_from_ptr(read, target, stable); read(old@key) },\n"
            "        }\n")), "P3-STALE-POINTER")
        reject("returned-domain-left", changed(shared, ("    finalize_domain(ended)\n", "")),
               "P5-SCOPE-OBLIGATION")
        reject("returned-domain-discarded", changed(shared, (
            "    let ended = unlink", "    unlink"), ("    finalize_domain(ended)\n", "    unit\n")),
            "P5-DISCARDABLE-REQUIRED")
        reject("other-domain-passed", changed(shared, (
            unlink_first, "unlink(lifetime_domain(), a, owner)")), "P3-DOMAIN-MISMATCH")
        reject("finalize-with-live-node", changed(shared, (
            "    let ended = unlink", "    finalize_domain(shared);\n    let ended = unlink")),
            "P3-GOVERNED-ROOTS-LIVE")

        # A consumed name stays taken in its own scope (section 27.1a).
        native(HERE / "renamed.nl", SINGLE)
        renamed = (HERE / "renamed.nl").read_text()
        reject("name-taken-in-scope", changed(renamed, (
            "let life = lifetime_domain()", "let region = lifetime_domain()"), (
            "loan_read(life)", "loan_read(region)"), ("region: life }", "region: region }")),
            "P5-DUPLICATE-BINDING")

        native(HERE / "transfer.nl", {
            (0, False): "A1 A2 F2 A3 F3 A4 F4 F1 A5 F5", (1, False): "N1",
            (2, False): "A1 N2 A3 F3 A4 F4 F1 A5 F5", (3, False): "A1 A2 F2 N3 A4 F4 F1 A5 F5",
            (4, False): "A1 A2 F2 A3 F3 N4 F1 A5 F5", (5, False): "A1 A2 F2 A3 F3 A4 F4 F1 N5"})
        transfer = (HERE / "transfer.nl").read_text()
        reject("grant-twice", changed(transfer, (
            "    release(relay(scratch));\n", "    release(relay(scratch));\n    release(scratch);\n")),
            "P3-USE-AFTER-CONSUME")
        reject("grant-dropped", changed(transfer, ("    release(relay(scratch));\n", "")),
               "P5-SCOPE-OBLIGATION")
        reject("grant-lost-on-failure", changed(transfer, (
            "None => { return life; }", "None => { return lifetime_domain(); }")),
            "P5-SCOPE-OBLIGATION")
        reject("grant-extra-on-failure", changed(transfer, (
            "    let scratch = match", "    let extra = lifetime_domain();\n    let scratch = match"), (
            "    release(relay(scratch));\n    life\n",
            "    release(relay(scratch));\n    finalize_domain(extra);\n    life\n")),
            "P5-SCOPE-OBLIGATION")
        reject("grant-forged", """fn forge(owner: Allocation, part: Storage) -> unit {
    let made = OneBacking { allocation: owner, raw: part };
    unit
}
fn main() -> unit { unit }
""", "P8-SIGNATURE-PRECISION")
        reject("grant-forged-local", """fn main() -> unit {
    match try_allocate_one<u8>() { None => { unit }, Some(grant) => {
        let OneBacking { allocation, raw } = grant;
        let made = OneBacking { allocation: allocation, raw: raw };
        let OneBacking { allocation, raw } = made;
        deallocate(allocation, raw)
    }, }
}
""", "P8-BODY-PROFILE")

        for name, fields in (("ptr", "at: ptr<u8>"), ("ptr-copy", "at: ptr<u8>, seen: u8"),
                             ("link", "life: LifetimeDomain, at: Option<ptr<Node>>"),
                             ("nested", "owned: Kept")):
            reject(f"member-{name}", "struct Node { key: u8, next: Option<ptr<Node>> }\n"
                   "struct Kept { life: LifetimeDomain }\n"
                   f"struct Held {{ {fields} }}\nfn main() -> unit {{ unit }}\n",
                   "PRODUCT-MEMBER-TYPE")
        accept("no-pointer", """struct Kept { life: LifetimeDomain, seen: u8 }
fn close(kept: Kept) -> u8 { let Kept { life, seen } = kept; finalize_domain(life); seen }
fn main() -> unit { let seen = close(Kept { life: lifetime_domain(), seen: u8(5) }); assert(seen == u8(5)); }
""", {(0, False): ""})


if __name__ == "__main__":
    main(*sys.argv[1:])
