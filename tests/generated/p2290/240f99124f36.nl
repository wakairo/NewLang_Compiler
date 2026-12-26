fn main() -> unit {
    let octet = u8(1);
    let amount = usize(42);
    assert(amount <= usize(255));
    loan_read(octet) { |target|
        let narrowed = u8(amount);
        replace(target, narrowed);
        unit
    };
    unit
}
