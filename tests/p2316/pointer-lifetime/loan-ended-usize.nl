fn read_mode(input: ref<read,usize>) -> usize {
    read(input)
}

fn main() -> unit {
    let mode = usize(38);
    let token = loan_read(mode) { |outer|
        let local = usize(61);
        loan_read(local) { |inside| ptr_from_ref(inside) }
    };
    let current = loan_read(mode) { |r| read_mode(r) };
    assert(current == usize(38));
    unit
}
