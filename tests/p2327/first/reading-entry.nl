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

fn main() -> unit {
    let observed = process(sample(u8(2)));
    assert(observed == u8(2));
    unit
}
