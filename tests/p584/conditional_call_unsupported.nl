fn echo(x: u8, y: u8) -> u8 {
    if (usize(2) < usize(7)) { x } else { y }
}

fn main() -> unit {
    echo(u8(0), u8(255));
    unit
}
