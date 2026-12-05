fn forward(heading: usize, mark: u8, spare: u8) -> u8 {
    return take_right(spare, mark);
}

fn take_right(left: u8, right: u8) -> u8 {
    right
}

fn marker() -> u8 {
    u8(73)
}

fn main() -> unit {
    let heading = usize(1037);
    let original = u8(212);
    let answer = forward(heading, marker(), take_right(u8(17), original));
    let held = answer;
    let unchanged = original;
    return unit;
}
