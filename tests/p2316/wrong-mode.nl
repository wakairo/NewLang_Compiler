fn set_counter(target: ref<write,usize>, next: usize) -> unit {
    store(target, next)
}

fn main() -> unit {
    let count = usize(19);
    loan_read(count) { |r| set_counter(r, usize(41)) };
    unit
}
