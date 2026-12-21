struct Dial { reading: u8, sibling: u8 }
fn route(dest: ref<write,Dial>, cell: ref<write,u8>, which: bool, input: Dial) -> Dial {
    let outcome = if (which) {
        let old = replace(dest@reading, input@reading);
        store(cell, input@sibling);
        Dial { reading: old, sibling: read(cell) }
    } else {
        Dial { reading: read(dest@reading), sibling: read(cell) }
    };
    Dial { reading: outcome@reading, sibling: read(cell) }
}
fn main() -> unit {
    let dest = Dial { reading: u8(23), sibling: u8(27) };
    let cell = u8(19);
    let input = Dial { reading: u8(33), sibling: u8(37) };
    let skipped = loan_write(dest) { |d| loan_write(cell) { |c| route(d, c, false, input) } };
    assert(skipped@reading == u8(23));
    assert(skipped@sibling == u8(19));
    assert(dest@reading == u8(23));
    assert(dest@sibling == u8(27));
    assert(cell == u8(19));
    let updated = loan_write(dest) { |d| loan_write(cell) { |c| route(d, c, true, input) } };
    assert(updated@reading == u8(23));
    assert(updated@sibling == u8(37));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(27));
    assert(cell == u8(37));
    unit
}
