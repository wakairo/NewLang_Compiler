fn read_mode(input: ref<read,usize>) -> usize {
    read(input)
}

fn main() -> unit {
    let mode = usize(38);
    let sibling = usize(61);
    let address = {
        let token = loan_read(mode) { |r| ptr_from_ref(r) };
        let alias = token;
        alias
    };
    let displaced = loan_write(mode) { |w| replace(w, usize(91)) };
    let current = loan_read_ptr(address) { |r| read_mode(r) };
    assert(displaced == usize(38));
    assert(current == usize(91));
    assert(mode == usize(91));
    assert(sibling == usize(61));
    unit
}
