sum Reading {
    Empty,
    Fresh(usize),
    Cached(usize),
    Nested(Detail),
    Optional(Option<u8>),
}
sum Detail { Number(usize), }
sum Marker { Stop, Pass }
struct Header { sum: u8 }

fn sum(value: usize) -> usize {
    value
}

fn detail(input: Detail) -> usize {
    match input {
        Number(value) => { sum(value) },
    }
}

fn option(input: Option<u8>) -> usize {
    match input {
        None => { usize(39) },
        Some(value) => {
            assert(value == u8(17));
            usize(41)
        },
    }
}

fn forward(input: Reading) -> Reading {
    let saved = input;
    saved
}

fn select(first: bool, value: usize) -> Reading {
    if (first) {
        return Reading::Fresh(sum(value));
    } else {
        Reading::Cached(sum(value))
    }
}

fn observe(input: Reading) -> usize {
    match input {
        Empty => { usize(23) },
        Fresh(value) => { sum(value) },
        Cached(value) => { assert(value == usize(71)); usize(83) },
        Nested(inner) => { detail(inner) },
        Optional(inner) => { option(inner) },
    }
}

fn mark(input: Marker) -> usize {
    match input {
        Stop => { usize(101) },
        Pass => { usize(103) },
    }
}

fn main() -> unit {
    let first = select(usize(1) < usize(2), usize(71));
    let forwarded = forward(first);
    let second = forward(select(usize(2) < usize(1), usize(71)));
    let a = observe(forwarded);
    let b = observe(first);
    let c = observe(second);
    let d = observe(Reading::Empty);
    let e = observe(Reading::Nested(Detail::Number(usize(89))));
    let f = observe(Reading::Optional(Option<u8>::Some(u8(17))));
    let g = observe(Reading::Optional(Option<u8>::None));
    let h = mark(Marker::Pass);
    let i = mark(Marker::Stop);
    let header = Header { sum: u8(9) };
    let sum = header@sum;
    assert(a == usize(71));
    assert(b == usize(71));
    assert(c == usize(83));
    assert(d == usize(23));
    assert(e == usize(89));
    assert(f == usize(41));
    assert(g == usize(39));
    assert(h == usize(103));
    assert(i == usize(101));
    assert(sum == u8(9));
    unit
}
