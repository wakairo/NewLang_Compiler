struct Dial { setting: u8, marker: u8 }

fn main() -> unit {
    let scalar = u8(17);
    let scalar_old = loan_write(scalar) { |target| replace(target, u8(73)) };
    let scalar_current = scalar;
    scalar_old;
    scalar_current;
    let dial = Dial{setting: u8(39), marker: u8(226)};
    let previous = loan_write(dial@setting) { |slot| replace(slot, u8(171)) };
    let current = dial@setting;
    let sibling = dial@marker;
    let old_copy = previous;
    unit
}
