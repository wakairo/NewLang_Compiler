fn relate(left: usize, right: usize) -> bool {
    let relation_value = left != right;
    relation_value
}
fn select_scale(flag: bool) -> u8 {
    if (flag) { let selected_true = u8(41); selected_true }
    else { let selected_false = u8(53); selected_false }
}
fn main() -> unit {
    let low = usize(2);
    let high = usize(3);
    let ascending = relate(low, high);
    let descending = relate(high, low);
    let coincident = relate(low, low);
    let result_ascending = select_scale(ascending);
    let result_descending = select_scale(descending);
    let result_coincident = select_scale(coincident);
    unit
}
