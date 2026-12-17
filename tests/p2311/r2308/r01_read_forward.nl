fn main() -> unit {
    let x = usize(7);
    let observed = loan_read(x) { |r|
        read(r)
    };
    assert(observed == usize(7));
    unit
}
