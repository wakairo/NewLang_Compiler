fn pick_bit(slot: bool) -> u8 {
    if (slot) {
        let then_value = u8(17);
        then_value
    } else {
        let else_value = u8(29);
        else_value
    }
}
fn receive_octet(input: u8) -> u8 { input }
fn main() -> unit {
    let upward = usize(2) < usize(3);
    let downward = usize(3) < usize(2);
    let first_result = receive_octet(pick_bit(upward));
    let second_result = receive_octet(pick_bit(downward));
    let third_result = receive_octet(pick_bit(upward));
    let after_up = upward;
    let after_down = downward;
    unit
}
