fn payload(input: u8) -> u8 {
    input
}

fn make(ready: bool, input: u8) -> Option<u8> {
    if (ready) {
        Option<u8>::Some(payload(input))
    } else {
        Option<u8>::None
    }
}

fn forward(input: Option<u8>) -> Option<u8> {
    let saved = input;
    saved
}

fn witness(value: u8) -> u8 {
    value
}

fn observe(input: Option<u8>) -> u8 {
    match input {
        Some(value) => { witness(value) },
        None => { witness(u8(91)) },
    }
}

fn main() -> unit {
    let present = make(usize(1) < usize(2), u8(37));
    let forwarded = forward(present);
    let missing = forward(make(usize(2) < usize(1), u8(38)));
    let observed = observe(forwarded);
    let defaulted = observe(missing);
    let retained = observe(present);
    assert(observed == u8(37));
    assert(defaulted == u8(91));
    assert(retained == u8(37));
    unit
}
