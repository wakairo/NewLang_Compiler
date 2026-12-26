fn main() -> unit {
    let p = { let x = u8(7); loan_read(x) { |r| ptr_from_ref(r) } };
    let observed = addr(p);
    unit
}
