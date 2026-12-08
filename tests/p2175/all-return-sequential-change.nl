struct PortState { mode: u8, sibling: u8 }

fn choose_mode(destination: ref<write,u8>, branch: bool) -> u8 {
    if (branch) {
        let first_old = replace(destination, u8(127));
        let second_old = replace(destination, u8(129));
        first_old;
        return second_old;
    } else {
        let first_old = replace(destination, u8(179));
        let second_old = replace(destination, u8(181));
        first_old;
        return second_old;
    }
}

fn main() -> unit {
    let left = PortState { mode: u8(73), sibling: u8(19) };
    let right = PortState { mode: u8(73), sibling: u8(23) };
    let yes = usize(1) < usize(2);
    let no = usize(2) < usize(1);
    let first = loan_write(left@mode) { |writer|
        choose_mode(writer, yes)
    };
    let second = loan_write(right@mode) { |writer|
        choose_mode(writer, no)
    };
    let left_current = left@mode;
    let right_current = right@mode;
    let left_sibling = left@sibling;
    let right_sibling = right@sibling;
    first;
    second;
    left_current;
    right_current;
    left_sibling;
    right_sibling;
    unit
}
