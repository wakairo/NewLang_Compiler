struct ScanTag { lane: u8, revision: u8 }

fn main() -> unit {
    let tag = ScanTag{lane: u8(61), revision: u8(212)};
    let input_end = usize(30);
    let field_end = usize(23);
    let field_start = usize(7);
    let needed = field_end - field_start;
    let scanned = loop (cursor = usize(2)) {
        if (cursor < usize(14)) {
            continue(cursor + usize(3));
        } else {
            break cursor;
        }
    };
    let exit_cursor = scanned;
    let remaining = input_end - exit_cursor;
    let short = remaining < needed;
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
