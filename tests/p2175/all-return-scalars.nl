struct PortState { mode: u8, sibling: usize, tag: u8 }

fn choose_mode(destination: ref<write,u8>, branch: bool, input: usize) -> usize {
    if (branch) {
        let quotient = input / usize(4);
        let remainder = input % usize(4);
        let comparison = quotient < remainder;
        comparison;
        let sum = usize(6) + usize(5);
        let difference = sum - usize(4);
        let product = difference * usize(3);
        let normal_value = product / usize(5);
        normal_value == usize(4);
        difference <= usize(7);
        normal_value > usize(3);
        product >= sum;
        replace(destination, u8(97));
        return normal_value;
    } else {
        let quotient = input / usize(5);
        let remainder = input % usize(5);
        quotient >= remainder;
        let total = usize(9) + usize(4);
        replace(destination, u8(107));
        return total - usize(8);
    }
}

fn main() -> unit {
    let first = PortState { mode: u8(12), sibling: usize(95), tag: u8(7) };
    let second = PortState { mode: u8(23), sibling: usize(96), tag: u8(9) };
    let yes = usize(1) < usize(4);
    let no = usize(4) < usize(1);
    let input = if (yes) { usize(23) } else { usize(28) };
    let first_result = loan_write(first@mode) { |writer|
        choose_mode(writer, yes, input)
    };
    let second_result = loan_write(second@mode) { |writer|
        choose_mode(writer, no, usize(23))
    };
    let current_first = first@mode;
    let current_second = second@mode;
    let first_sibling = first@sibling;
    let second_sibling = second@sibling;
    first_result;
    second_result;
    current_first;
    current_second;
    first_sibling;
    second_sibling;
    unit
}
