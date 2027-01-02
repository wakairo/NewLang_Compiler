fn kept(n: usize) -> usize {
    n
}

fn main() -> unit {
    let x = u8(7);
    let p = loan_read(x) { |r| ptr_from_ref(r) };
    let original = addr(p);
    let coordinate = uintptr(original);
    let residue = coordinate % usize(16);
    let again = kept(residue);
    let same = again == residue;
    assert(same);
    unit
}
