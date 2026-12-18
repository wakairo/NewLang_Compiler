fn read_mode(input: ref<read,usize>) -> usize {
    read(input)
}

fn main() -> unit {
    let mode = usize(38);
    let token = {
        let mode = usize(61);
        loan_read(mode) { |r| ptr_from_ref(r) }
    };
    let current = loan_read(mode) { |r| read_mode(r) };
    assert(current == usize(38));
    unit
}
