struct Sample { count: u8 }
sum Reading { Ready(Sample) }

fn process(value: Reading) -> u8 {
    let first = loan_write(value) { |root|
        match root {
            Ready(payload) => {
                let old = replace(payload, Sample { count: u8(3) });
                old@count
            },
        }
    };
    let displaced = loan_write(value) { |root|
        replace(root, Reading::Ready(Sample { count: u8(4) }))
    };
    match displaced {
        Ready(old) => { assert(old@count == u8(3)); first },
    }
}

fn main() -> unit {
    let original = process(Reading::Ready(Sample { count: u8(2) }));
    assert(original == u8(2));
    unit
}
