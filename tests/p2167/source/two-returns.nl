struct Choice { pos: usize, mark: u8 }
fn select(left: Choice, right: Choice, stop: bool) -> Choice {
    if (stop) { return left; } else { return right; }
}
fn main() -> unit {
    let yes = usize(1) < usize(8);
    let no = usize(8) < usize(1);
    let left = Choice { pos: usize(171), mark: u8(31) };
    let right = Choice { mark: u8(47), pos: usize(281) };
    let first = select(left, right, yes);
    let second = select(left, right, no);
    let first_value = first@pos;
    let second_value = second@pos;
    unit
}
