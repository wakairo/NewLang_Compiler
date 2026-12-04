struct ReceiveTag { route: u8, version: u8 }

fn needs_more(available: usize, required: usize) -> bool {
    let insufficient = available < required;
    return insufficient;
}

fn main() -> unit {
    let tag = ReceiveTag{route: u8(41), version: u8(207)};
    let input_end = usize(146);
    let cursor = usize(129);
    let available = input_end - cursor;
    let field_end = usize(23);
    let field_start = usize(7);
    let required = field_end - field_start;
    let insufficient = needs_more(available, required);
    let short = insufficient;
    let displaced = if (short) {
        let saved_route = tag@route;
        let saved_version = tag@version;
        saved_route;
        saved_version;
        return unit;
    } else {
        loan_write(tag@route) { |slot| replace(slot, u8(146)) }
    };
    let current = tag@route;
    let sibling = tag@version;
    displaced;
    current;
    sibling;
    unit
}
