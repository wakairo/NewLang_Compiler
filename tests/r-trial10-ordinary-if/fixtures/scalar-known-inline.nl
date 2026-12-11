fn forward_octet(parcel: u8) -> u8 { parcel }
fn main() -> unit {
    // Known, exact quantity comparisons select one arm each.
    let direct_true = forward_octet(if (usize(2) < usize(3)) { let inline_first = u8(17); inline_first } else { u8(29) });
    let direct_false = forward_octet(if (usize(3) < usize(2)) { u8(17) } else { let inline_second = u8(29); inline_second });
    unit
}
