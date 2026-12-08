struct PortState { mode: u8, sibling: u8, tag: usize }

fn exit_then(destination: ref<write,u8>, exit_now: bool) -> u8 {
    let previous = if (exit_now) {
        let old = replace(destination, u8(127));
        return old;
    } else {
        replace(destination, u8(179));
        usize(5)
    };
    previous;
    u8(1)
}

fn exit_else(destination: ref<write,u8>, continue_now: bool) -> u8 {
    let previous = if (continue_now) {
        replace(destination, u8(211))
    } else {
        let old = replace(destination, u8(223));
        return old;
    };
    previous
}

fn main() -> unit {
    let first_port = PortState { mode: u8(73), sibling: u8(19), tag: usize(301) };
    let second_port = PortState { mode: u8(73), sibling: u8(23), tag: usize(301) };
    let third_port = PortState { mode: u8(73), sibling: u8(29), tag: usize(301) };
    let fourth_port = PortState { mode: u8(73), sibling: u8(31), tag: usize(301) };
    let yes = usize(1) < usize(2);
    let no = usize(2) < usize(1);
    let first = loan_write(first_port@mode) { |writer|
        exit_then(writer, yes)
    };
    let second = loan_write(second_port@mode) { |writer|
        exit_then(writer, no)
    };
    let third = loan_write(third_port@mode) { |writer|
        exit_else(writer, yes)
    };
    let fourth = loan_write(fourth_port@mode) { |writer|
        exit_else(writer, no)
    };
    let first_current = first_port@mode;
    let second_current = second_port@mode;
    let third_current = third_port@mode;
    let fourth_current = fourth_port@mode;
    let first_sibling = first_port@sibling;
    let second_sibling = second_port@sibling;
    let third_sibling = third_port@sibling;
    let fourth_sibling = fourth_port@sibling;
    first;
    second;
    third;
    fourth;
    first_current;
    second_current;
    third_current;
    fourth_current;
    first_sibling;
    second_sibling;
    third_sibling;
    fourth_sibling;
    unit
}
