struct Two { a: LifetimeDomain, b: LifetimeDomain, value: usize }
fn main() -> unit {
    let s0 = Two { a: lifetime_domain(), b: lifetime_domain(), value: usize(0) };
    let n = loop (s = s0, i = usize(0)) {
        let Two { a, b, value } = s;
        if (i < usize(3)) { continue(Two { a: b, b: a, value: i }, i + usize(1)); }
        else { finalize_domain(a); finalize_domain(b); break i; }
    };
    assert(n == usize(3))
}
