struct Counter { life: LifetimeDomain, value: usize }
fn main() -> unit {
    let first = Counter { life: lifetime_domain(), value: usize(0) };
    let second = Counter { life: lifetime_domain(), value: usize(0) };
    let result = loop (a = first, b = second, i = usize(0)) {
        if (i < usize(2)) {
            if (i == usize(0)) {
                let Counter { life, value } = a;
                continue(Counter { life: life, value: usize(11) }, b, i + usize(1));
            } else {
                let Counter { life, value } = b;
                continue(a, Counter { life: life, value: usize(22) }, i + usize(1));
            }
        } else {
            let Counter { life: la, value: va } = a;
            let Counter { life: lb, value: vb } = b;
            assert(va == usize(11) && vb == usize(22));
            finalize_domain(la);
            finalize_domain(lb);
            break i;
        }
    };
    assert(result == usize(2))
}
