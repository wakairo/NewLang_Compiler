struct Dial { reading: u8, sibling: u8 }

sum Path { Early, Later }

fn route(dest: ref<write,u8>, outer: Path, inner: bool) -> u8 {
    match outer {
        Early => { return u8(61); },
        Later => {
            if (inner) { return u8(73); } else { unit };
            unit
        },
    };
    replace(dest, u8(99))
}

fn main() -> unit {
    let dest = Dial { reading: u8(23), sibling: u8(27) };
    let first = loan_write(dest@reading) { |w| route(w, Path::Early, false) };
    assert(first == u8(61));
    assert(dest@reading == u8(23));
    let second = loan_write(dest@reading) { |w| route(w, Path::Later, true) };
    assert(second == u8(73));
    assert(dest@reading == u8(23));
    let third = loan_write(dest@reading) { |w| route(w, Path::Later, false) };
    assert(third == u8(23));
    assert(dest@reading == u8(99));
    assert(dest@sibling == u8(27));
    unit
}
