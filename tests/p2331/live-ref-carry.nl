fn main() -> unit {
    let cell = u8(7);
    loan_read(cell) { |slot|
        loop (i = slot) { continue(i); };
        unit
    };
    unit
}
