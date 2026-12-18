sum sum { Tag(u8), tag(u8), switch, }

fn choose(input: sum) -> u8 {
    match input {
        switch => { u8(5) },
        Tag(value) => { value },
        tag(value) => { assert(value == u8(8)); u8(11) },
    }
}

fn main() -> unit {
    let a = choose(sum::Tag(u8(8)));
    let b = choose(sum::tag(u8(8)));
    let c = choose(sum::switch);
    assert(a == u8(8));
    assert(b == u8(11));
    assert(c == u8(5));
    unit
}
