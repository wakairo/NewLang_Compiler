fn choose_divisor(older: usize, newer: usize) -> usize {
    if (older == usize(95)) {
        newer
    } else {
        usize(1)
    }
}

fn observe(value: usize, expected: usize) -> unit {
    if (value == expected) {
        unit
    } else {
        loop () {
            continue(usize(0));
        }
    }
}

fn main() -> unit {
    let cell = usize(95);
    let sampled = loan_write(cell) { |w|
        choose_divisor(replace(w, usize(12)), replace(w, usize(0)))
    };
    assert(sampled != usize(0));
    let divisor = sampled;
    let quotient = usize(95) / divisor;
    observe(quotient, usize(7));
    observe(cell, usize(0));
    unit
}
