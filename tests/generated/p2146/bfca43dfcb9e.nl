struct Gauge { limit: u8, stamp: u8 }

fn tune(slot: ref<write,u8>, value: u8) -> u8 {
    let target = slot;
    let displaced = replace(target, value);
    displaced
}

fn main() -> unit {
    let gauge = Gauge{stamp: u8(233), limit: u8(46)};
    let request = u8(179);
    let previous = loan_read(request) { |permit|
        let access = permit;
        tune(access, request)
    };
    let current = gauge@limit;
    let sibling = gauge@stamp;
    let previous_copy = previous;
    return unit;
}
