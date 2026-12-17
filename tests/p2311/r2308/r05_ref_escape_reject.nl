fn main() -> unit {
    let x = usize(4);
    let escaped = loan_read(x) { |r|
        r
    };
    read(escaped);
    unit
}
