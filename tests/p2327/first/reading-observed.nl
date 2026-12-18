struct Sample { count: u8 }
sum Reading { Empty, Ready(Sample), Cached(Sample), }

fn sample(n: u8) -> Reading {
    Reading::Ready(Sample { count: n })
}

fn process(value: Reading) -> u8 {
    let previous = loan_write(value) { |parent|
        match parent {
            Empty => { u8(0) },
            Ready(payload) => {
                let old = replace(payload, Sample { count: u8(3) });
                old@count
            },
            Cached(payload) => {
                let current = read(payload);
                current@count
            },
        }
    };
    let displaced = loan_write(value) { |parent|
        replace(parent, Reading::Ready(Sample { count: u8(4) }))
    };
    previous
}

struct Trace { before: u8, old_tag: u8, old_value: u8, current: u8 }

fn sequence(value: Reading) -> Trace {
    let previous = loan_write(value) { |parent|
        match parent {
            Cached(payload) => { let seen = read(payload); seen@count },
            Empty => { u8(0) },
            Ready(payload) => {
                let old = replace(payload, Sample { count: u8(3) });
                old@count
            },
        }
    };
    let displaced = loan_write(value) { |parent|
        replace(parent, Reading::Ready(Sample { count: u8(4) }))
    };
    let old_tag = match displaced {
        Empty => { u8(1) },
        Ready(_) => { u8(2) },
        Cached(_) => { u8(3) },
    };
    let old_value = match displaced {
        Empty => { u8(0) },
        Ready(payload) => { payload@count },
        Cached(payload) => { payload@count },
    };
    let current = loan_read(value) { |parent|
        match parent {
            Ready(payload) => { let seen = read(payload); seen@count },
            Empty => { u8(0) },
            Cached(payload) => { let seen = read(payload); seen@count },
        }
    };
    Trace { before: previous, old_tag: old_tag, old_value: old_value, current: current }
}

fn main() -> unit {
    let original = sample(u8(2));
    let a = sequence(original);
    let held = match original {
        Ready(payload) => { payload@count },
        Cached(payload) => { payload@count },
        Empty => { u8(0) },
    };
    let b = sequence(Reading::Cached(Sample { count: u8(7) }));
    let c = sequence(Reading::Empty);
    let aa = a@before;
    let ab = a@old_tag;
    let ac = a@old_value;
    let ad = a@current;
    let ba = b@before;
    let bb = b@old_tag;
    let bc = b@old_value;
    let bd = b@current;
    let ca = c@before;
    let cb = c@old_tag;
    let cc = c@old_value;
    let cd = c@current;
    assert(aa == u8(2));
    assert(ab == u8(2));
    assert(ac == u8(3));
    assert(ad == u8(4));
    assert(held == u8(2));
    assert(ba == u8(7));
    assert(bb == u8(3));
    assert(bc == u8(7));
    assert(bd == u8(4));
    assert(ca == u8(0));
    assert(cb == u8(1));
    assert(cc == u8(0));
    assert(cd == u8(4));
    unit
}
