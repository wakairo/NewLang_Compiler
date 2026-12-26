struct Gauge { limit: u8, stamp: u8 }

fn tune(slot: ref<write,u8>, value: u8) -> u8 {
    let target = slot;
    let displaced = replace(target, value);
    displaced
}

fn main() -> unit {
    let gauge = Gauge{stamp: u8(233), limit: u8(46)};
    let request = u8(179);
    let previous = loan_write(gauge@limit) { |permit|
        let access = permit;
        access
    };
    let escaped = tune(previous, request);
    let current = gauge@limit;
    let sibling = gauge@stamp;
    let previous_copy = escaped;
    return unit;
}
