struct Choice { pos: usize, mark: u8 }
fn select(left: Choice, right: Choice, stop: bool) -> Choice {
    let kept = if (stop) { return left; } else { right };
    Choice { pos: kept@pos, mark: u8(93) }
}
fn main() -> unit {
    let yes = usize(1) < usize(8);
    let no = usize(8) < usize(1);
    let left = Choice { pos: usize(171), mark: u8(31) };
    let right = Choice { mark: u8(47), pos: usize(281) };
    let early = select(left, right, yes);
    let onward = select(left, right, no);
    let early_pos = early@pos;
    let early_mark = early@mark;
    let onward_pos = onward@pos;
    let onward_mark = onward@mark;
    unit
}
