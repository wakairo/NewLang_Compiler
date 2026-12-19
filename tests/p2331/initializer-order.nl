fn main() -> unit {
    let cell = u8(7);
    let out = loop (
        first = loan_write(cell) { |slot| replace(slot, u8(8)) },
        second = u16(loan_read(cell) { |slot| read(slot) })
    ) {
        if (first == u8(7)) { break second; }
        else { break u16(999); }
    };
    assert(out == u16(8));
    unit
}
