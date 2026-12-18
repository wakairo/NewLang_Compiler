fn read_counter(input: ref<read,usize>) -> usize {
    let copied = input;
    read(copied)
}

fn main() -> unit {
    let count = usize(19);
    let other = usize(73);
    let observed = loan_read(count) { |ref_count| read_counter(ref_count) };
    assert(observed == usize(19));
    assert(count == usize(19));
    assert(other == usize(73));
    unit
}
