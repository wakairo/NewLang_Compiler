struct PortState { mode: u8, sibling: usize, tag: u8 }

fn return_unchanged(destination: ref<write,u8>, continue_now: bool) -> unit {
    let width = if (continue_now) {
        replace(destination, u8(97));
        usize(5)
    } else {
        return unit;
    };
    width;
    unit
}

fn normal_unchanged(destination: ref<write,u8>, continue_now: bool) -> u8 {
    if (continue_now) {
        unit
    } else {
        let old = replace(destination, u8(107));
        return old;
    };
    u8(11)
}

fn main() -> unit {
    let first = PortState { mode: u8(12), sibling: usize(95), tag: u8(7) };
    let second = PortState { mode: u8(23), sibling: usize(96), tag: u8(9) };
    let choose = usize(1) < usize(4);
    loan_write(first@mode) { |writer| return_unchanged(writer, choose) };
    let result = loan_write(second@mode) { |writer| normal_unchanged(writer, choose) };
    let first_current = first@mode;
    let second_current = second@mode;
    let first_sibling = first@sibling;
    let second_sibling = second@sibling;
    result;
    first_current;
    second_current;
    first_sibling;
    second_sibling;
    unit
}
