struct ScanTag { lane: u8, revision: u8 }

fn main() -> unit {
    let tag = ScanTag{lane: u8(61), revision: u8(212)};
    let input_end = usize(30);
    let field_end = usize(23);
    let field_start = usize(7);
    let needed = field_end - field_start;
    let last_start = input_end - needed;
    let scanned = loop (cursor = usize(2)) {
        if (cursor < usize(11)) {
            continue(cursor + usize(3));
        } else {
            break cursor;
        }
    };
    let exit_cursor = scanned;
    let short = last_start < exit_cursor;
    let displaced = if (short) {
        return unit;
    } else {
        loan_write(tag@lane) { |slot| replace(slot, u8(149)) }
    };
    let current = tag@lane;
    let sibling = tag@revision;
    let old = displaced;
    unit
}
