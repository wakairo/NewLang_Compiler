struct StreamWindow { capacity: u8, retries: u8 }

fn write_limit(target: ref<write,u8>, next: u8) -> u8 {
    replace(target, next)
}

fn main() -> unit {
    let config = StreamWindow{retries: u8(53), capacity: u8(199)};
    let requested = u8(7);
    let previous = loan_write(config@retries) { |destination|
        let displaced = write_limit(destination, requested);
        displaced
    };
    let current = config@retries;
    let sibling = config@capacity;
    let old_copy = previous;
    return unit;
}
