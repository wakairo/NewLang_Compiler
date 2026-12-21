struct Reading { value: u8, untouched: u8 }

fn main() -> unit {
    let reading = Reading { value: u8(23), untouched: u8(71) };
    let seen = loan_read(reading) { |r| read(r@value) };
    let old = loan_write(reading) { |w| replace(w@value, u8(41)) };
    let current = loan_read(reading) { |r| read(r@value) };
    assert(seen == u8(23));
    assert(old == u8(23));
    assert(current == u8(41));
    assert(reading@untouched == u8(71));
    unit
}
