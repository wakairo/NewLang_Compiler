struct DecodeDestination { mode: u8, marker: u8 }

fn too_short(remaining: usize, requested: usize) -> bool {
    remaining < requested
}

fn main() -> unit {
    let destination = DecodeDestination{mode: u8(62), marker: u8(211)};
    let extent = usize(203);
    let cursor = usize(150);
    let remaining = extent - cursor;
    let width = usize(54);
    let short = too_short(remaining, width);
    let decision = short;
    let displaced = if (decision) {
        usize(1) < usize(4);
        return unit;
    } else {
        usize(1) < usize(4);
        loan_write(destination@mode) { |slot| replace(slot, u8(173)) }
    };
    let current = destination@mode;
    let sibling = destination@marker;
    displaced;
    current;
    sibling;
    unit
}
