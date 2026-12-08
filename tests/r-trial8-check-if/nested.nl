struct Flag { selected: u8, neighbor: u8 }

fn nested_path(outer: bool, inner: bool) -> u8 {
    let flag = Flag { selected: u8(24), neighbor: u8(96) };
    let result = if (outer) {
        if (inner) {
            loan_write(flag@selected) { |early| replace(early, u8(68)) };
            return flag@selected;
        } else {
            loan_write(flag@selected) { |continuing| replace(continuing, u8(38)) };
            flag@selected
        }
    } else {
        flag@selected
    };
    result
}

fn main() -> unit {
    let small = usize(1);
    let large = usize(4);
    let take_then = small < large;
    let take_else = large < small;
    nested_path(take_then, take_then);
    nested_path(take_then, take_else);
    nested_path(take_else, take_then);
    unit
}
