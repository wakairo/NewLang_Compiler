struct Octet<T> { marker: u8, value: T }
sum Input { tag(byte), Tag(bool), Delta(i32), Quiet(unit), NoValue }

fn octet(value: byte) -> usize {
    value;
    usize(37)
}

fn observe(input: Input) -> usize {
    match input {
        NoValue => { usize(17) },
        Delta(n) => { assert(n == i32(-5)); usize(23) },
        Tag(b) => { assert(b); usize(29) },
        Quiet(_) => { usize(31) },
        tag(b) => { octet(b) },
    }
}

fn one_unit() -> unit {
    unit
}

fn main() -> unit {
    let input = u8(67);
    let raw = byte(input);
    let boxed = Octet<byte> { marker: u8(3), value: raw };
    let a = observe(Input::NoValue);
    let b = observe(Input::Delta(i32(-5)));
    let c = observe(Input::Tag(usize(1) < usize(2)));
    let d = observe(Input::Quiet(one_unit()));
    let e = observe(Input::tag(boxed@value));
    assert(a == usize(17));
    assert(b == usize(23));
    assert(c == usize(29));
    assert(d == usize(31));
    assert(e == usize(37));
    unit
}
