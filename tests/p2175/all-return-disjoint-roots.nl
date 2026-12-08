struct PortState { mode: u8, sibling: u8 }

fn choose_two(left: ref<write,u8>, right: ref<write,u8>, branch: bool) -> u8 {
    if (branch) {
        let old = replace(left, u8(79));
        return old;
    } else {
        let old = replace(right, u8(88));
        return old;
    }
}

fn main() -> unit {
    let first = PortState { mode: u8(12), sibling: u8(95) };
    let second = PortState { mode: u8(34), sibling: u8(96) };
    let small = usize(1);
    let large = usize(4);
    let take_first = small < large;
    let old = loan_write(first@mode) { |left|
        loan_write(second@mode) { |right|
            choose_two(left, right, take_first)
        }
    };
    let first_mode = first@mode;
    let second_mode = second@mode;
    let first_sibling = first@sibling;
    let second_sibling = second@sibling;
    old;
    first_mode;
    second_mode;
    first_sibling;
    second_sibling;
    unit
}
