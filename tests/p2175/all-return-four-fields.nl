struct Tag { id: u8 }
struct PortState { spare: Tag, sibling: usize, pad: u8, mode: u8 }

fn choose_mode(destination: ref<write,u8>, branch: bool) -> u8 {
    if (branch) {
        let old = replace(destination, u8(79));
        return old;
    } else {
        let old = replace(destination, u8(88));
        return old;
    }
}

fn main() -> unit {
    let port = PortState { spare: Tag { id: u8(37) }, sibling: usize(95), pad: u8(7), mode: u8(12) };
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
    let saved = port@spare;
    let id = saved@id;
    id;
    first;
    after_first;
    preserved_first;
    second;
    after_second;
    preserved_second;
    unit
}
