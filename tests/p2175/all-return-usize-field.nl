struct PortState { mode: usize, sibling: usize, tag: u8 }

fn choose_mode(destination: ref<write,usize>, branch: bool) -> usize {
    if (branch) {
        let old = replace(destination, usize(279));
        return old;
    } else {
        let old = replace(destination, usize(288));
        return old;
    }
}

fn main() -> unit {
    let port = PortState { mode: usize(12), sibling: usize(95), tag: u8(7) };
    let small = usize(1);
    let large = usize(4);
    let take_then = small < large;
    let take_else = large < small;
    let first = loan_write(port@mode) { |writer|
        choose_mode(writer, take_then)
    };
    let after_first = port@mode;
    let preserved_first = port@sibling;
    let second = loan_write(port@mode) { |writer|
        choose_mode(writer, take_else)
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
