struct Reading { count: usize, tag: u8 }
fn main() -> unit {
    let reading = Reading { count: usize(57), tag: u8(19) };
    let observed = if (usize(8) < usize(9)) { reading@count } else { usize(43) };
    unit
}
