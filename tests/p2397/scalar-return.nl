struct Dial { reading: u8, sibling: u8 }

fn relay(source: ref<read,Dial>, dest: ref<write,Dial>, which: bool, incoming: Dial) -> u8 {
    let initial = read(source@reading);
    if (which) {
            let displaced = replace(dest@reading, incoming@reading);
            return displaced;
    } else {
        let saved = read(dest@reading);
        return saved;
    }
}

fn main() -> unit {
    let source = Dial { reading: u8(13), sibling: u8(15) };
    let dest = Dial { reading: u8(23), sibling: u8(27) };
    let incoming = Dial { reading: u8(33), sibling: u8(37) };
    let first = loan_read(source) { |r|
        loan_write(dest) { |w| relay(r, w, true, incoming) }
    };
    assert(first == u8(23));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(27));
    let second = loan_read(source) { |r|
        loan_write(dest) { |w| relay(r, w, false, incoming) }
    };
    assert(second == u8(33));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(27));
    unit
}
