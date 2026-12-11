struct Sample { changed: u8, untouched: u8 }
fn main() -> unit {
    let record = Sample { changed: u8(11), untouched: u8(32) };
    let bad = if (usize(2) < usize(3)) { record } else { u8(7) };
    unit
}
