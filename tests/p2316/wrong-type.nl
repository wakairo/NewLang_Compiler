fn set_counter(target: ref<write,usize>, next: usize) -> unit {
    store(target, next)
}

fn main() -> unit {
    let count = u8(19);
    loan_write(count) { |w| set_counter(w, usize(41)) };
    unit
}
