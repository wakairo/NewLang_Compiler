struct ModeLatch { mode: u8, mask: u8 }

fn change_mode(cell: ref<write,u8>, incoming: u8) -> u8 {
    replace(cell, incoming)
}

fn revise_mode() -> u8 {
    let latch = ModeLatch{mode: u8(37), mask: u8(202)};
    let displaced = loan_write(latch@mode) { |cell|
        let previous = change_mode(cell, u8(149));
        previous
    };
    latch@mode;
    latch@mask;
    displaced
}

fn main() -> unit {
    let received = revise_mode();
    let reported = received;
    return unit;
}
