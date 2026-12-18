sum Datum { Blank, Low(usize), High(usize) }

fn incoming(n: usize) -> usize {
    n
}

fn take_pair(first: Datum, second: Datum) -> usize {
    let a = match first {
        High(value) => { value },
        Blank => { usize(0) },
        Low(value) => { value },
    };
    let b = match second {
        Low(value) => { value },
        High(value) => { value },
        Blank => { usize(0) },
    };
    assert(a == usize(11));
    assert(b == usize(22));
    b
}

fn main() -> unit {
    let seen = take_pair(Datum::Low(incoming(usize(11))), Datum::High(incoming(usize(22))));
    assert(seen == usize(22));
    unit
}
