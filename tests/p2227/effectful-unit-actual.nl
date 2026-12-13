struct Dial { setting: u8, marker: u8 }

fn consume(x: unit, y: u8) -> u8 { y }

fn main() -> unit {
    let dial = Dial{setting: u8(39), marker: u8(226)};
    let previous = loan_write(dial@setting) { |slot|
        consume({ let first = replace(slot, u8(77)); unit }, replace(slot, u8(171)))
    };
    let current = dial@setting;
    let sibling = dial@marker;
    let old_copy = previous;
    unit
}
