fn set_counter(target: ref<write,usize>, next: usize) -> unit {
    store(target, next)
}

fn main() -> unit {
    let count = usize(19);
    let set_counter = usize(73);
    loan_write(count) { |w| set_counter(w, usize(41)) };
    unit
}
