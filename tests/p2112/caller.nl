struct ModeState { active: u8, staged: u8 }

fn main() -> unit {
    let destination = ModeState{active: u8(67), staged: u8(203)};
    let input_end = usize(36);
    let field_end = usize(25);
    let field_start = usize(7);
    let needed = field_end - field_start;
    let last_start = input_end - needed;
    let scanned = loop (cursor = usize(3)) {
        if (cursor < usize(15)) {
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
        let incoming = destination@staged;
        loan_write(destination@active) { |slot| replace(slot, incoming) }
    };
    let active = destination@active;
    let staged = destination@staged;
    let old = displaced;
    unit
}
