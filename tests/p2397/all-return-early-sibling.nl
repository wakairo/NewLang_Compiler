struct PortState { mode: u8, sibling: usize, tag: u8 }

fn choose_mode(destination: ref<write,u8>, branch: bool, skip: bool) -> u8 {
    if (skip) { return u8(63); } else { unit };
    if (branch) {
        let old = replace(destination, u8(79));
        return old;
    } else {
        return u8(61);
    }
}

fn main() -> unit {
    let port = PortState { mode: u8(12), sibling: usize(95), tag: u8(7) };
    let small = usize(1);
    let large = usize(4);
    let take_then = small < large;
    let take_else = large < small;
    let first = loan_write(port@mode) { |writer|
        choose_mode(writer, take_then, false)
    };
    let after_first = port@mode;
    let preserved_first = port@sibling;
    let second = loan_write(port@mode) { |writer|
        choose_mode(writer, take_else, false)
    };
    let after_second = port@mode;
    let preserved_second = port@sibling;
    first;
    after_first;
    preserved_first;
    second;
    after_second;
    preserved_second;
    unit
}
