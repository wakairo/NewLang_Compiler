fn main() -> unit {
    let byte_cell = u8(33);
    let replace = u8(6);
    let earlier = loan_write(byte_cell) { |slot|
        let prior = replace(slot, u8(9));
        prior
    };
    let current = byte_cell;
    earlier;
    current;
    unit
}
