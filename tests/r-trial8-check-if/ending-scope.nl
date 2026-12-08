struct Dial { rate: u8, trace: u8 }

fn escaping(choose: bool) -> unit {
    let station = Dial { rate: u8(11), trace: u8(99) };
    let escaped = if (choose) {
        loan_write(station@rate) { |left| left }
    } else {
        loan_write(station@rate) { |right| right }
    };
    escaped;
    unit
}

fn main() -> unit {
    unit
}
