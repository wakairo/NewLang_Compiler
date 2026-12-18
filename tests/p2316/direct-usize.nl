fn main() -> unit {
    let count = usize(19);
    let other = usize(73);
    let initial = loan_read(count) { |r| read(r) };
    let displaced = loan_write(count) { |w|
        store(w, usize(41));
        replace(w, usize(57))
    };
    let current = loan_read(count) { |r| read(r) };
    assert(initial == usize(19));
    assert(displaced == usize(41));
    assert(current == usize(57));
    assert(count == usize(57));
    assert(other == usize(73));
    unit
}
