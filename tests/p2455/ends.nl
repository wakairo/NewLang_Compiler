fn f(n: usize) -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(g) => {
            let OneBacking { allocation, raw } = g;
            let d = lifetime_domain();
            let s = into_slot<u8>(raw);
            let p = loan_read(d) { |l| initialize(s, u8(3), l) };
            loop (i = usize(0), m = m8(200)) {
                if (i < n) {
                    continue(i + usize(1), m + m);
                } else {
                    let spare = u8(9);
                    loan_write(spare) { |b| loan_read(d) { |l| swap(ref_from_ptr(write, p, l), b) } };
                    let e = loan_exclusive_read(d) { |z|
                        let (old, empty) = take(p, z);
                        assert(old == u8(9));
                        empty
                    };
                    let r = erase_slot<u8>(e);
                    deallocate(allocation, r);
                    finalize_domain(d);
                    break unit;
                }
            };
            unit
        },
    }
}
fn main() -> unit {
    f(usize(2));
    unit
}
