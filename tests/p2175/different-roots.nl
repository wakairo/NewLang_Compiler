struct Readings { level: u8, cached: u8 }
fn overwrite_reading(dst: ref<write,u8>, incoming: u8) -> u8 {
    replace(dst, incoming)
}
fn retain_reading(dst: ref<write,u8>, incoming: u8) -> u8 {
    let previous = replace(dst, incoming);
    let saved = previous;
    return saved;
}
fn main() -> unit {
    let primary = Readings{level: u8(47), cached: u8(129)};
    let secondary = Readings{cached: u8(83), level: u8(211)};
    let old_primary = loan_write(primary@level) { |writer| overwrite_reading(writer, u8(155)) };
    let old_secondary = loan_write(secondary@cached) { |writer| retain_reading(writer, old_primary) };
    let selected_old = if (usize(4) < usize(11)) {
        loan_write(secondary@level) { |writer| replace(writer, old_primary) }
    } else {
        loan_write(primary@cached) { |writer| replace(writer, old_secondary) }
    };
    let last_old = loan_write(primary@cached) { |writer| replace(writer, selected_old) };
    let observed_primary = old_primary;
    let observed_secondary = old_secondary;
    let observed_selected = selected_old;
    let observed_last = last_old;
    let final_primary_level = primary@level;
    let final_primary_cached = primary@cached;
    let final_secondary_level = secondary@level;
    let final_secondary_cached = secondary@cached;
    return unit;
}
