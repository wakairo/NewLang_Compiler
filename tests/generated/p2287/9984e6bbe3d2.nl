struct Counter { live: usize, sibling: u8 }

fn main() -> unit {
    let counter = Counter{live: usize(6), sibling: u8(10)};
    let observed = loop (phase = usize(0)) {
        if (counter@live != usize(0)) {
            loan_write(counter@live) { |slot| replace(slot, usize(0)); unit };
            let quotient = usize(24) / counter@live;
            break quotient;
        } else {
            break phase;
        }
    };
    observed;
    unit
}
