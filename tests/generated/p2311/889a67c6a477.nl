fn main() -> unit {
    let read = usize(1);
    let x = usize(7);
    let observed = loan_read(x) { |r|
        read(r)
    };
    assert(observed == usize(7));
    unit
}
