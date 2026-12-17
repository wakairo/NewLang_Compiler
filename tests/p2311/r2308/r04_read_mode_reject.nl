fn main() -> unit {
    let x = usize(4);
    loan_read(x) { |r|
        store(r, usize(9))
    };
    unit
}
