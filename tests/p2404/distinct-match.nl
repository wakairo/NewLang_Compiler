struct Dial { reading: u8, sibling: u8 }
sum Path { Early, Later }

fn relay(source: ref<read,u8>, dest: ref<write,u8>, which: Path, incoming: Dial) -> Dial {
    let initial = read(source);
    let old = match which {
        Early => {
            let displaced = replace(dest, incoming@reading);
            displaced
        },
        Later => {
            let displaced = replace(dest, incoming@sibling);
            displaced;
            u8(41)
        },
    };
    Dial { reading: old, sibling: initial }
}

fn main() -> unit {
    let source = Dial { reading: u8(13), sibling: u8(15) };
    let dest = Dial { reading: u8(23), sibling: u8(27) };
    let incoming = Dial { reading: u8(33), sibling: u8(37) };
    let first = loan_read(source@reading) { |r|
        loan_write(dest@reading) { |w| relay(r, w, Path::Early, incoming) }
    };
    assert(first@reading == u8(23));
    assert(first@sibling == u8(13));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(27));
    let other = Dial { reading: u8(23), sibling: u8(27) };
    let second = loan_read(source@reading) { |r|
        loan_write(other@reading) { |w| relay(r, w, Path::Later, incoming) }
    };
    assert(second@reading == u8(41));
    assert(second@sibling == u8(13));
    assert(other@reading == u8(37));
    assert(other@sibling == u8(27));
    assert(dest@reading == u8(33));
    unit
}
