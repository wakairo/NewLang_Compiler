fn exchange_counter(target: ref<write,usize>, next: usize) -> usize {
    replace(target, next)
}

fn main() -> unit {
    let count = usize(19);
    let other = usize(0);
    let displaced = loan_write(count) { |w| exchange_counter(w, usize(41)) };
    assert(displaced != usize(0));
    let quotient = usize(76) / other;
    quotient;
    unit
}
