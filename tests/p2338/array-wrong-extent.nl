fn transport(input: Array<u8,2>) -> Array<u8,2> { input }
fn main() -> unit {
    let original = Array<u8,1>{u8(72)};
    transport(original);
    unit
}
