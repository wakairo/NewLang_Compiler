fn main() -> unit {
    let byte_cell = usize(33);
    let earlier = loan_write(byte_cell) { |slot|
        let prior = replace(slot, usize(9));
        prior;
        slot
    };
    let current = byte_cell;
    earlier;
    current;
    unit
}
