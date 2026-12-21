struct Dial { reading: u8, sibling: u8 }

fn tune(dest: ref<write,u8>, next: Dial) -> Dial {
    let previous = replace(dest, next@reading);
    Dial { reading: previous, sibling: next@sibling }
}
fn main() -> unit {
    let dest = Dial { reading: u8(23), sibling: u8(27) };
    let next = Dial { reading: u8(33), sibling: u8(37) };
    let result = loan_write(dest@reading) { |w| tune(w, next) };
    assert(result@reading == u8(23));
    assert(result@sibling == u8(37));
    assert(dest@reading == u8(33));
    assert(dest@sibling == u8(27));
    unit
}
