"""Issue #110 actual-source P1/N1/N2; public checked-view E1-E6 in unit tests.

C behavior is downstream execution evidence, never a provenance/stability check.
"""
from pathlib import Path
import re
import sys
import tempfile
from checked_c_v0_test import negative, positive, run


def main() -> None:
    compiler, cc = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="newlang-local-root-") as temp:
        root = Path(temp)
        p1 = """fn main() -> unit {
    let x = u8(7);
    let p = loan_read(x) { |r|
        ptr_from_ref(r)
    };
    loan_read_ptr(p) { |r2|
        ptr_from_ref(r2);
        unit
    };
    unit
}
"""
        positive(root, compiler, cc, "p1", p1)
        emitted = (root / "p1.c").read_text(encoding="utf-8")
        local = re.search(r"const uint8_t (nl_local_\d+) = 7;", emitted)
        first = re.search(r"const uint8_t \*const (nl_local_\d+) = &(nl_local_\d+);", emitted)
        receive = re.search(r"const uintptr_t (nl_local_\d+) = (nl_loan_result_\d+);", emitted)
        if not local or not first or not receive or first[2] != local[1]:
            raise SystemExit("E7: missing checked local/address/result receiving")
        second = re.search(rf"const uint8_t \*const (nl_local_\d+) = \(const uint8_t \*\){receive[1]};", emitted)
        if not second or second[1] == first[1] or f"(void)(uintptr_t){second[1]};" not in emitted:
            raise SystemExit("E7: missing fresh scoped ref and actual ptr_from_ref use")
        if "unchecked" in p1 or "loan_read" in emitted or "ptr_from_ref" in emitted:
            raise SystemExit("E8/authority boundary lost")

        mutation = """fn main() -> unit {
    let x = u8(7);
    let p = loan_read(x) { |r|
        ptr_from_ref(r)
    };
    let old = loan_write(x) { |w|
        replace(w, u8(9))
    };
    old;
    loan_read_ptr(p) { |r2|
        ptr_from_ref(r2);
        unit
    };
    unit
}
"""
        positive(root, compiler, cc, "mutation", mutation)
        mutated = (root / "mutation.c").read_text(encoding="utf-8")
        mutable_root = re.search(r"(?m)^\s*uint8_t (nl_local_\d+) = 7;$", mutated)
        first_ptr = (
            re.search(
                rf"const uint8_t \*const (nl_local_\d+) = &"
                rf"({mutable_root[1] if mutable_root else 'never'});",
                mutated,
            )
            if mutable_root
            else None
        )
        persisted = re.search(
            r"const uintptr_t (nl_local_\d+) = (nl_loan_result_\d+);",
            mutated,
        )
        write_ref = (
            re.search(
                rf"(?m)^\s*uint8_t \*const (nl_local_\d+) = &"
                rf"{mutable_root[1]};$",
                mutated,
            )
            if mutable_root
            else None
        )
        replace_old = re.search(
            r"const uint8_t (nl_replace_old_\d+) = \*(nl_local_\d+);",
            mutated,
        )
        if (
            not mutable_root
            or not first_ptr
            or not persisted
            or not write_ref
            or not replace_old
            or replace_old[2] != write_ref[1]
            or not re.search(rf"(nl_incoming_\d+) = 9;[^{{}}]*\*{write_ref[1]} = \1;", mutated)
        ):
            raise SystemExit("stable-root lowering lost root/write/replace identity")
        scalar_result = re.search(r"\buint8_t (nl_loan_result_\d+);", mutated)
        old_binding = (
            re.search(
                rf"const uint8_t (nl_local_\d+) = {scalar_result[1]};",
                mutated,
            )
            if scalar_result
            else None
        )
        if not scalar_result or not old_binding:
            raise SystemExit("replace old-value loan result was not received")
        reacquired = re.search(
            rf"const uint8_t \*const (nl_local_\d+) = \(const uint8_t \*\){persisted[1]};",
            mutated,
        )
        if not reacquired or reacquired[1] in (first_ptr[1], write_ref[1]):
            raise SystemExit("preexisting ptr was not used for fresh reacquisition")
        if (
            "loan_write" in mutated
            or "replace(" in mutated
            or "loan_read" in mutated
            or "ptr_from_ref" in mutated
            or "unchecked" in mutated
        ):
            raise SystemExit("stable-root Checked-C authority boundary lost")

        pointer_slot = """fn main() -> unit {
    let x = u8(11);
    let y = u8(22);
    let z = u8(33);
    let p = loan_read(x) { |r| ptr_from_ref(r) };
    let q = loan_read(y) { |r| ptr_from_ref(r) };
    let last = loan_read(z) { |r| ptr_from_ref(r) };
    let first_copy = p;
    let before = loan_read_ptr(p) { |r| read(r) };
    let old = loan_write(p) { |slot| replace(slot, q) };
    let second_copy = loan_write(p) { |slot| read(slot) };
    let after = loan_read_ptr(p) { |r| read(r) };
    loan_write(p) { |slot| store(slot, last) };
    let current = loan_read_ptr(p) { |r| read(r) };
    let original_copy = loan_read_ptr(first_copy) { |r| read(r) };
    let replaced = loan_read_ptr(old) { |r| read(r) };
    let saved = loan_read_ptr(second_copy) { |r| read(r) };
    assert(before == u8(11));
    assert(after == u8(22));
    assert(current == u8(33));
    assert(original_copy == u8(11));
    assert(replaced == u8(11));
    assert(saved == u8(22));
}
"""
        positive(root, compiler, cc, "pointer_slot", pointer_slot)
        branch_slot = """fn choose(change: bool) -> u8 {
    let x = u8(31);
    let y = u8(59);
    let p = loan_read(x) { |r| ptr_from_ref(r) };
    let q = loan_read(y) { |r| ptr_from_ref(r) };
    if (change) {
        loan_write(p) { |slot| store(slot, q) };
        return loan_read_ptr(p) { |r| read(r) };
    } else {};
    loan_read_ptr(p) { |r| read(r) }
}
fn main() -> unit {
    let changed = choose(true);
    let unchanged = choose(false);
    assert(changed == u8(59));
    assert(unchanged == u8(31));
}
"""
        positive(root, compiler, cc, "pointer_slot_branch", branch_slot)
        slot_prefix = "fn main()->unit{let x=u8(7);let p=loan_read(x){|r|ptr_from_ref(r)};"
        for name, body, diagnostic in (
            ("slot_type", "loan_write(p){|w|store(w,u8(9))};", "P3-TYPE-MISMATCH"),
            ("slot_escape", "let bad=loan_write(p){|w|w};", "P8-EXIT-DEPENDENCY"),
            ("slot_address", "loan_write(p){|w|ptr_from_ref(w)};",
             "P3-POINTER-SLOT-POINTER-PROFILE"),
        ):
            negative(root, compiler, name, slot_prefix + body + "unit}\n", diagnostic)

        # Ordinary ptr Copy use and discarded ptr-producing loan remain bounded.
        positive(root, compiler, cc, "copy", "fn main()->unit{let x=u8(7);let p=loan_read(x){|r|ptr_from_ref(r)};let q=p;loan_read_ptr(q){|s|ptr_from_ref(s);unit};unit}\n")
        positive(root, compiler, cc, "discard", "fn main()->unit{let x=u8(7);loan_read(x){|r|ptr_from_ref(r)};unit}\n")
        positive(root, compiler, cc, "unit", "fn main()->unit{let x=u8(7);loan_read(x){|r|ptr_from_ref(r);unit};unit}\n")
        positive(root, compiler, cc, "nested", "fn main()->unit{let x=u8(7);loan_read(x){|r|loan_read(x){|s|ptr_from_ref(s);unit};ptr_from_ref(r);unit};unit}\n")
        negative(root, compiler, "n1", "fn main()->unit{let x=u8(7);let bad=loan_read(x){|r|r};unit}\n", "P8-EXIT-DEPENDENCY")
        negative(root, compiler, "write_escape", "fn main()->unit{let x=u8(7);let bad=loan_write(x){|w|w};unit}\n", "P8-EXIT-DEPENDENCY")
        negative(root, compiler, "n2", "fn main()->unit{let p={let x=u8(7);loan_read(x){|r|ptr_from_ref(r)}};loan_read_ptr(p){|r2|unit};unit}\n", "P3-STALE-POINTER")
        positive(root, compiler, cc, "scalar_read",
                 "fn main()->unit{let x=u8(7);let y=loan_read(x){|r|u8(9)};y;unit}\n")
        # A pointer can outlive its referent: C carries it as an address value.
        ended = Path(__file__).resolve().parents[1] / "fixtures/local_ended_pointer.nl"
        positive(root, compiler, cc, "ended", ended.read_text(encoding="utf-8"))
    print("local-root + stable-root mutation actual-source C17/native; write escape/stale reject before emission; semantic evidence in unit tests")


if __name__ == "__main__":
    main()
