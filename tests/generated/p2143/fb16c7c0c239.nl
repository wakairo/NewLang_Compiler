struct DecoderCell { value: u8, neighbour: u8 }

fn main() -> unit {
    let cell = DecoderCell{value: u8(43), neighbour: u8(219)};
    let final = usize(120);
    let consumed = usize(91);
    let left = final - consumed;
    let width = usize(28);
    let previous = if (left < width) {
        { return u8(11); }
    } else {
        loan_write(cell@value) { |target| replace(target, u8(173)) }
    };
    let current = cell@value;
    let sibling = cell@neighbour;
    previous;
    current;
    sibling;
    unit
}
