fn keep(value: u8) -> u8 { value }
fn deliver_choice(value: u8, other: u8) -> u8 {
    let copied = value;
    copied
}

fn main() -> unit {
    let small = deliver_choice(if (usize(4) < usize(7)) {
        let good = keep(u8(19));
        good
    } /* choice */
else {
        keep(u8(71))
    }, keep(u8(83)));
    let large = deliver_choice(if (usize(40) < usize(7)) {
        let good = keep(u8(19));
        good
    } /* choice */
else {
        keep(u8(71))
    }, keep(u8(83)));
    let first_copy = small;
    let second_copy = large;
}
