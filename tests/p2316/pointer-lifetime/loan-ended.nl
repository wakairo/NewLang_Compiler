fn read_mode(input: ref<read,u8>) -> u8 {
    read(input)
}

fn main() -> unit {
    let mode = u8(38);
    let token = loan_read(mode) { |outer|
        let local = u8(61);
        loan_read(local) { |inside| ptr_from_ref(inside) }
    };
    let current = loan_read(mode) { |r| read_mode(r) };
    assert(current == u8(38));
    unit
}
