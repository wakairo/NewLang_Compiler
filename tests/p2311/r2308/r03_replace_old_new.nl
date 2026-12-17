fn main() -> unit {
    let x = usize(4);
    let old = loan_write(x) { |w|
        replace(w, usize(9))
    };
    let current = loan_read(x) { |r|
        read(r)
    };
    assert(old == usize(4));
    assert(current == usize(9));
    unit
}
