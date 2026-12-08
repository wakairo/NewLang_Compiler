struct Choice { left: u8, right: u8 }
fn choose(flag: bool, alternate: bool, original: Choice) -> Choice {
    if (flag) {
        if (alternate) { original } else { Choice { right: u8(74), left: u8(52) } }
    } else {
        Choice { left: u8(91), right: u8(22) }
    }
}
fn main() -> unit {
    let yes = usize(3) == usize(3);
    let no = usize(3) == usize(5);
    let original = Choice { left: u8(19), right: u8(43) };
    let first = choose(yes, yes, original);
    let second = choose(yes, no, original);
    let third = choose(no, yes, original);
    let first_left = first@left;
    let first_right = first@right;
    let second_left = second@left;
    let second_right = second@right;
    let third_left = third@left;
    let third_right = third@right;
    unit
}
