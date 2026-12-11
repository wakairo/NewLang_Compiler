struct Receipt { quantity: usize, tag: u8 }
fn under(left: usize, right: usize) -> bool { left < right }
fn choose_receipt(left: Receipt, right: Receipt, flag: bool) -> Receipt {
    if (flag) { left } else { right }
}
fn main() -> unit {
    let low = Receipt { tag: u8(19), quantity: usize(513) };
    let high = Receipt { tag: u8(19), quantity: usize(887) };
    let initial_low_tag = low@tag;
    let initial_low_quantity = low@quantity;
    let initial_high_tag = high@tag;
    let initial_high_quantity = high@quantity;
    let true_choice = under(usize(2), usize(3));
    let false_choice = under(usize(3), usize(2));
    let kept = choose_receipt(low, high, true_choice);
    let Receipt { tag, quantity } = kept;
    let rejected = choose_receipt(low, high, false_choice);
    let other_tag = rejected@tag;
    let other_quantity = rejected@quantity;
    let final_low_tag = low@tag;
    let final_low_quantity = low@quantity;
    let final_high_tag = high@tag;
    let final_high_quantity = high@quantity;
    unit
}
