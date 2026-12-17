struct Pair { current: u8, sibling: u8 }
fn main() -> unit {
    let pair = Pair { current: u8(5), sibling: u8(12) };
    let old = loan_write(pair@current) { |slot| replace(slot, u8(7)) };
    let current = pair@current;
    let sibling = pair@sibling;
    old;
    current;
    sibling;
    unit
}
