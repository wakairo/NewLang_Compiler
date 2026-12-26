fn main() -> unit {
    let input = Array<u8,2>{u8(17), u8(23)};
    let wide = u32(256);
    loan_read(input) { |root| u8(wide) };
    unit
}
