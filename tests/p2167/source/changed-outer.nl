struct Choice { pos: usize, mark: u8 }
struct Outcome { selected: Choice, after: usize, sibling: u8 }
fn update(original: Choice, next: usize, flag: bool) -> Outcome {
    let selected = if (flag) {
        let before = loan_write(original@pos) { |target| replace(target, next) };
        Choice { pos: before, mark: u8(41) }
    } else {
        original
    };
    Outcome { selected: selected, after: original@pos, sibling: original@mark }
}
fn main() -> unit {
    let yes = usize(7) > usize(3);
    let no = usize(3) > usize(7);
    let original = Choice { pos: usize(109), mark: u8(71) };
    let first = update(original, usize(407), yes);
    let second = update(original, usize(911), no);
    let original_pos = original@pos;
    unit
}
