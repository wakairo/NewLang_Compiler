fn transport(input: Array<u8,2>) -> Array<u8,2> { return input; }
fn main() -> unit {
    let original = Array<u8,2>{u8(72), u8(203)};
    let copy = transport(original);
    copy;
    original;
    unit
}
