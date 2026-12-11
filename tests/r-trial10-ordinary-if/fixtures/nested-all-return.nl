fn forecast(outer: bool, inner: bool) -> u8 {
    if (outer) {
        if (inner) {
            let both_true = u8(68);
            return both_true;
        } else {
            let outer_only = u8(38);
            return outer_only;
        }
    } else {
        let outer_false = u8(24);
        return outer_false;
    };
    let impossible_tail = u8(241);
    impossible_tail
}
fn main() -> unit {
    let both_result = forecast(usize(2) < usize(3), usize(2) < usize(3));
    let outer_result = forecast(usize(2) < usize(3), usize(3) < usize(2));
    let neither_result = forecast(usize(3) < usize(2), usize(2) < usize(3));
    unit
}
