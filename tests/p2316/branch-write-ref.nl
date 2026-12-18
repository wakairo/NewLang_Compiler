fn read_or_exchange(target: ref<write,usize>, next: usize, exchange: bool) -> usize {
    let alias = target;
    if (exchange) { replace(alias, next) } else { read(alias) }
}

fn main() -> unit {
    let first = usize(19);
    let second = usize(73);
    let displaced = loan_write(first) { |w| read_or_exchange(w, usize(41), usize(0) < usize(1)) };
    let copied = loan_write(second) { |w| read_or_exchange(w, usize(41), usize(1) < usize(0)) };
    assert(displaced == usize(19));
    assert(first == usize(41));
    assert(copied == usize(73));
    assert(second == usize(73));
    unit
}
