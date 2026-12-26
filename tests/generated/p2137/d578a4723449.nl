fn keep_left(left: u8, right: u8) -> u8 {
    let saved = left;
    saved
}

fn main() -> unit {
    let west = u8(37);
    let east = u8(186);
    let forward = keep_left(usize(37), east);
    let backward = keep_left(east, west);
    let after = west;
    unit
}
