fn run(x: usize, c: bool) -> u8 {
    if (x <= usize(4)) {
    let v0 = x;
    let table = Array<u8,4>{u8(10), u8(11), u8(12), u8(13)};
    let v1 = v0;
    loan_read(table) { |r| read(element(array_span(r), v1)) }
    } else { u8(0) }
}
fn main() -> unit { unit }
