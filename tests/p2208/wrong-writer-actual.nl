struct StreamWindow { capacity: u8, retries: u8 }

fn write_limit(target: ref<write,u8>, next: u8) -> u8 {
    replace(target, next)
}

fn main() -> unit {
    let config = StreamWindow{retries: u8(226), capacity: u8(39)};
    let requested = usize(171);
    let previous = loan_write(config@capacity) { |lend|
        let prior = write_limit(lend, requested);
        prior
    };
    let current = config@capacity;
    let sibling = config@retries;
    let old_copy = previous;
    return unit;
}
