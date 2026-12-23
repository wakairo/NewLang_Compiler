struct Node { p: u8, q: usize }
fn exchange(a: ref<write, Node>, b: ref<write, Node>) -> unit {
    swap(a, b)
}
fn f(n: usize) -> m8 {
    match try_allocate_one<Node>() {
        None => { m8(0) },
        Some(g) => {
            let OneBacking { allocation, raw } = g;
            let d = lifetime_domain();
            let s = into_slot<Node>(raw);
            let p = loan_read(d) { |l| initialize(s, Node { p: u8(3), q: n }, l) };
            let spare = Node { p: u8(9), q: usize(1) };
            loop (i = usize(0), m = m8(200)) {
                loan_write(spare) { |b| loan_read(d) { |l| exchange(ref_from_ptr(write, p, l), b) } };
                if (i < n) {
                    continue(i + usize(1), m + m);
                } else {
                    let e = loan_exclusive_read(d) { |z|
                        let (old, empty) = take(p, z);
                        let v = old@p;
                        assert(v == u8(9));
                        empty
                    };
                    let r = erase_slot<Node>(e);
                    deallocate(allocation, r);
                    finalize_domain(d);
                    break m;
                }
            }
        },
    }
}
fn main() -> unit {
    let m = f(usize(2));
    let k = m == m8(32);
    unit
}
