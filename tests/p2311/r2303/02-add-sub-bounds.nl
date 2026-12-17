fn adjust(route: usize) -> u8 {
    let count = if (route == usize(0)) {
        u8(8)
    } else {
        u8(244)
    };
    assert(count <= u8(244));
    let raised = count + u8(11);
    assert(raised >= u8(19));
    let fixed = raised;
    fixed - u8(19)
}

fn observe(value: u8, expected: u8) -> unit {
    if (value == expected) {
        unit
    } else {
        loop () {
            continue();
        }
    }
}

fn main() -> unit {
    let low = adjust(usize(0));
    observe(low, u8(0));
    let high = adjust(usize(1));
    observe(high, u8(236));
    unit
}
