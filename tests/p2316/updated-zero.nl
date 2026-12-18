fn set_counter(target: ref<write,usize>, next: usize) -> unit {
    store(target, next)
}

fn main() -> unit {
    let count = usize(19);
    assert(count != usize(0));
    loan_write(count) { |w| set_counter(w, usize(0)) };
    let quotient = usize(76) / count;
    quotient;
    unit
}
