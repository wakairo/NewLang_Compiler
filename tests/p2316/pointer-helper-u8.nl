fn read_mode(input: ref<read,u8>) -> u8 {
    let permission = input;
    read(permission)
}

fn main() -> unit {
    let mode = u8(38);
    let sibling = u8(61);
    let address = loan_read(mode) { |r| ptr_from_ref(r) };
    let alias = address;
    let displaced = loan_write(mode) { |w| replace(w, u8(91)) };
    let current = loan_read_ptr(alias) { |view| read_mode(view) };
    assert(displaced == u8(38));
    assert(current == u8(91));
    assert(mode == u8(91));
    assert(sibling == u8(61));
    unit
}
