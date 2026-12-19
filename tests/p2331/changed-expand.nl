fn test(a: u16, b: u16) -> u32 {
    let item = a;
    if (item < u16(90)) {
        loan_write(item) { |target| store(target, b) };
        u32(item) + u32(4294967206)
    } else { u32(0) }
}
fn main() -> unit { unit }
