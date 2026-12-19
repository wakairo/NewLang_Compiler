sum Mark { Missing, Largo(usize), Short(u8) }

fn main() -> unit {
    let input = Array<u8,2>{u8(3), u8(19)};
    let mark = Mark::Largo(usize(1));
    let escaped = loan_read(input) { |parent|
        match mark {
            Missing => { usize(0) },
            Largo(_) => { usize(1) },
            Short(_) => { usize(0) },
        };
        element(array_span(parent), usize(1))
    };
    let value = read(escaped);
    assert(value == u8(19));
    unit
}
