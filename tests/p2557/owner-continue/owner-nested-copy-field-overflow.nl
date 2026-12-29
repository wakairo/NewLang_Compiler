struct Values { data: usize }
struct Owning { life: LifetimeDomain, values: Values }
fn main() -> unit {
    let initial = Owning { life: lifetime_domain(), values: Values { data: usize(0) } };
    let final = loop (s = initial, i = usize(0)) {
        let Owning { life, values } = s;
        if (i == usize(0)) {
            let next = Values { data: usize(18446744073709551615) };
            continue(Owning { life: life, values: next }, usize(1));
        } else {
            let next = Values { data: values@data + usize(1) };
            break Owning { life: life, values: next };
        }
    };
    let Owning { life, values } = final;
    assert(values@data == usize(1));
    finalize_domain(life)
}
