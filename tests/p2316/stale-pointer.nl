fn read_mode(input: ref<read,u8>) -> u8 {
    read(input)
}

fn main() -> unit {
    let address = {
        let inside = u8(38);
        loan_read(inside) { |r| ptr_from_ref(r) }
    };
    let current = loan_read_ptr(address) { |view| read_mode(view) };
    current;
    unit
}
