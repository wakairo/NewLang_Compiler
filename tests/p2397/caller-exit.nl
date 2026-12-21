struct Dial { reading: u8, sibling: u8 }
sum Path { Early, Later }

fn relay(source: ref<read,Dial>, dest: ref<write,Dial>, which: Path, incoming: Dial) -> Dial {
    let initial = read(source@reading);
    let old = match which {
        Early => {
            let displaced = replace(dest@reading, incoming@reading);
            return Dial { reading: displaced, sibling: initial };
        },
        Later => { read(dest@reading) },
    };
    store(dest@reading, incoming@sibling);
    Dial { reading: old, sibling: incoming@sibling }
}

fn main() -> unit {
    let source = Dial { reading: u8(13), sibling: u8(15) };
    let dest = Dial { reading: u8(23), sibling: u8(27) };
    let incoming = Dial { reading: u8(33), sibling: u8(37) };
    let first = loan_read(source) { |r|
        loan_write(dest) { |w| relay(r, w, Path::Early, incoming) }
    };
    assert(first@reading == u8(23));
    assert(first@sibling == u8(13));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(27));
    let second = loan_read(source) { |r|
        loan_write(dest) { |w| relay(r, w, Path::Later, incoming) }
    };
    assert(second@reading == u8(33));
    assert(second@sibling == u8(37));
    assert(dest@reading == u8(37));
    assert(dest@sibling == u8(27));
    unit
}
