struct Pair { first: u8, second: u8 }
sum PairOption { Missing, Present(Pair) }

fn edit(value: PairOption) -> Pair {
    match value {
        Missing => { Pair { first: u8(0), second: u8(0) } },
        Present(pair) => {
            let old = loan_write(pair@first) { |field|
                replace(field, u8(8))
            };
            assert(old == u8(2));
            pair
        },
    }
}

fn main() -> unit {
    let original = Pair { first: u8(2), second: u8(5) };
    let result = edit(PairOption::Present(original));
    assert(result@first == u8(8));
    assert(result@second == u8(5));
    assert(original@first == u8(2));
    unit
}
