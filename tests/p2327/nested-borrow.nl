struct Pair { left: u8, right: u8 }
sum Inner { Absent, Present(Pair) }
sum Outer { Missing, Nested(Inner) }

fn observe(container: Outer) -> u8 {
    loan_read(container) { |root|
        match root {
            Missing => { u8(0) },
            Nested(inner) => {
                match inner {
                    Absent => { u8(1) },
                    Present(payload) => {
                        let copied = read(payload);
                        copied@right
                    },
                }
            },
        }
    }
}

fn update(container: Outer) -> u8 {
    let old = loan_write(container) { |root|
        match root {
            Missing => { u8(0) },
            Nested(inner) => {
                match inner {
                    Absent => { u8(1) },
                    Present(payload) => {
                        let copied = replace(payload, Pair { left: u8(6), right: u8(7) });
                        copied@left
                    },
                }
            },
        }
    };
    let after = observe(container);
    assert(after == u8(7));
    old
}

fn clear(container: Outer) -> Outer {
    loan_write(container) { |root|
        match root {
            Missing => { Outer::Missing },
            Nested(_) => { replace(root, Outer::Missing) },
        }
    }
}

fn main() -> unit {
    let x = Outer::Nested(Inner::Present(Pair { left: u8(3), right: u8(4) }));
    let previous = update(x);
    let original = observe(x);
    let displaced = clear(x);
    let restored = observe(displaced);
    assert(previous == u8(3));
    assert(original == u8(4));
    assert(restored == u8(4));
    unit
}
