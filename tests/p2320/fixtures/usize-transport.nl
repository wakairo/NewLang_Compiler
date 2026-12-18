fn payload(input: usize) -> usize {
    input
}

fn make(ready: bool, input: usize) -> Option<usize> {
    if (ready) {
        Option<usize>::Some(payload(input))
    } else {
        Option<usize>::None
    }
}

fn forward(input: Option<usize>) -> Option<usize> {
    let saved = input;
    saved
}

fn witness(value: usize) -> usize {
    value
}

fn observe(input: Option<usize>) -> usize {
    match input {
        None => { witness(usize(1003)) },
        Some(value) => { witness(value) },
    }
}

fn main() -> unit {
    let present = make(usize(1) < usize(2), usize(613));
    let forwarded = forward(present);
    let missing = forward(make(usize(2) < usize(1), usize(614)));
    let observed = observe(forwarded);
    let defaulted = observe(missing);
    let retained = observe(present);
    assert(observed == usize(613));
    assert(defaulted == usize(1003));
    assert(retained == usize(613));
    unit
}
