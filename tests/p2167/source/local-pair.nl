struct Pair { mode: u8, stable: u8 }
fn main() -> unit {
    let lower = usize(3) < usize(7);
    let higher = usize(7) < usize(3);
    let input = Pair { mode: u8(5), stable: u8(13) };
    let first = if (lower) {
        input
    } else {
        Pair { stable: u8(13), mode: u8(91) }
    };
    let second = if (higher) { input } else { Pair { mode: u8(91), stable: u8(13) } };
    let Pair { mode, stable } = first;
    let other_mode = second@mode;
    let other_stable = second@stable;
    let retained = input@mode;
    unit
}
