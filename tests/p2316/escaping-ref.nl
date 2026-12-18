fn read_counter(input: ref<read,usize>) -> usize {
    read(input)
}

fn main() -> unit {
    let count = usize(19);
    let escaped = loan_read(count) { |r| r };
    let observed = read_counter(escaped);
    observed;
    unit
}
