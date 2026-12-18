fn read_mode(input: ref<read,u8>) -> u8 {
    read(input)
}

fn main() -> unit {
    let mode = u8(38);
    let sibling = u8(61);
    let address = {
        let token = loan_read(mode) { |r| ptr_from_ref(r) };
        let alias = token;
        alias
    };
    let displaced = loan_write(mode) { |w| replace(w, u8(91)) };
    let current = loan_read_ptr(address) { |r| read_mode(r) };
    assert(displaced == u8(38));
    assert(current == u8(91));
    assert(mode == u8(91));
    assert(sibling == u8(61));
    unit
}
