fn transport(input: Array<u8,2>) -> Array<u8,2> { input }
fn main() -> unit {
    let original = Array<u8,2>{u8(72), u8(203)};
    let caller = transport(original);
    let picked = loan_read(caller) { |origin|
        let window = array_span(origin);
        let index = usize(1);
        if (index < len(window)) { read(element(window, index)) } else { u8(0) }
    };
    assert(picked == u8(203));
    unit
}
