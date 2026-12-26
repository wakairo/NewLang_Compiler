struct Bins { count: usize, octet: u8 }
fn main() -> unit {
    let bins = Bins { count: usize(7), octet: u8(1) };
    let amount = usize(42);
    assert(amount <= usize(255));
    let old = loan_write(bins@octet) { |target|
        let saved = amount;
        let narrowed = u8(saved);
        replace(target, narrowed);
        target
    };
    let observed = bins@octet;
    let sibling = bins@count;
    old; observed; sibling;
    unit
}
