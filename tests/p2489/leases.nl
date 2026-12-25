struct Lease { region: LifetimeDomain, allotment: Allocation, location: ptr<u16>, }
struct Pair { a: u8, b: u8, }
struct Words { unit: u8, match: u8, }

fn fill(grant: OneBacking, first: u16) -> Lease {
    let OneBacking { raw: bytes, allocation: handle } = grant;
    let slot = into_slot<u16>(bytes);
    let region = lifetime_domain();
    let location = loan_read(region) { |stable| initialize(slot, first, stable) };
    Lease { region: region, allotment: handle, location: location }
}

fn close(lease: Lease) -> u16 {
    let Lease { region: r, allotment, location: p } = lease;
    let last = loan_read(r) { |stable|
        let root = ref_from_ptr(read, p, stable);
        read(root)
    };
    let empty = loan_exclusive_read(r) { |ending| destroy(p, ending) };
    finalize_domain(r);
    deallocate(allotment, erase_slot<u16>(empty));
    last
}

fn both(left: Lease, right: Lease) -> unit {
    let Lease { region: r1, allotment: a1, location: p1 } = left;
    let Lease { location: p2, region: r2, allotment: a2 } = right;
    let v1 = loan_read(r1) { |stable| let root = ref_from_ptr(read, p1, stable); read(root) };
    let v2 = loan_read(r2) { |stable| let root = ref_from_ptr(read, p2, stable); read(root) };
    assert(v1 == u16(41));
    assert(v2 == u16(42));
    let e2 = loan_exclusive_read(r2) { |ending| destroy(p2, ending) };
    finalize_domain(r2);
    deallocate(a2, erase_slot<u16>(e2));
    let e1 = loan_exclusive_read(r1) { |ending| destroy(p1, ending) };
    finalize_domain(r1);
    deallocate(a1, erase_slot<u16>(e1));
}

fn swapped(pair: Pair) -> u8 {
    let Pair { a: b, b: a } = pair;
    assert(b == u8(1));
    assert(a == u8(2));
    b
}

fn main() -> unit {
    let pair = Pair { a: u8(1), b: u8(2) };
    let first = swapped(pair);
    let Pair { a: x, b } = pair;
    assert(x == first);
    assert(b == u8(2));
    let words = Words { unit: u8(3), match: u8(4) };
    let Words { match: m, unit: u } = words;
    assert(u == u8(3));
    assert(m == u8(4));

    let region = lifetime_domain();
    finalize_domain(region);
    let left = match try_allocate_one<u16>() {
        None => { return unit; },
        Some(grant) => { fill(grant, u16(41)) },
    };
    let right = match try_allocate_one<u16>() {
        None => {
            let last = close(left);
            assert(last == u16(41));
            return unit;
        },
        Some(grant) => { fill(grant, u16(42)) },
    };
    both(left, right);
}
