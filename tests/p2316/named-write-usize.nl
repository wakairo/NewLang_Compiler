fn set_counter(target: ref<write,usize>, next: usize) -> unit {
    store(target, next)
}

fn exchange_counter(target: ref<write,usize>, next: usize) -> usize {
    replace(target, next)
}

fn select_sample(first: usize, second: usize) -> usize {
    if (first == usize(31)) { second } else { usize(0) }
}

fn main() -> unit {
    let count = usize(19);
    let other = usize(73);
    let sampled = loan_write(count) { |w|
        set_counter(w, usize(31));
        select_sample(exchange_counter(w, usize(47)), exchange_counter(w, usize(59)))
    };
    assert(sampled == usize(47));
    assert(count == usize(59));
    assert(other == usize(73));
    unit
}
