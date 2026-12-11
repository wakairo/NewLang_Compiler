struct Sample { changed: u8, untouched: u8 }
fn main() -> unit {
    let record = Sample { changed: u8(11), untouched: u8(32) };
    let gate = usize(2) < usize(3);
    let previous = if (gate) {
        loan_write(record@changed) { |slot| replace(slot, u8(23)) }
    } else {
        loan_write(record@changed) { |slot| replace(slot, u8(45)) }
    };
    let updated = record@changed;
    let sibling = record@untouched;
    unit
}
