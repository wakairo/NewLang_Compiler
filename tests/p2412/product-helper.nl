struct Reading { value: u8, untouched: u8 }

fn observe(input: ref<read,Reading>) -> u8 { read(input@value) }
fn revise(output: ref<write,Reading>, value: u8) -> u8 { replace(output@value, value) }

fn main() -> unit {
    let reading = Reading { value: u8(23), untouched: u8(71) };
    let seen = loan_read(reading) { |r| observe(r) };
    let old = loan_write(reading) { |w| revise(w, u8(41)) };
    let current = loan_read(reading) { |r| observe(r) };
    assert(seen == u8(23));
    assert(old == u8(23));
    assert(current == u8(41));
    assert(reading@untouched == u8(71));
    unit
}
