struct Valve { position: u8, serial: u8 }

fn return_then(choose: bool) -> u8 {
    let valve = Valve { position: u8(14), serial: u8(92) };
    let continued = if (choose) {
        let displaced = loan_write(valve@position) { |early|
            replace(early, u8(61))
        };
        displaced;
        return valve@position;
    } else {
        loan_write(valve@position) { |normal| replace(normal, u8(47)) };
        valve
    };
    continued@position
}

fn return_else(choose: bool) -> Valve {
    let valve = Valve { serial: u8(94), position: u8(17) };
    let previous = if (choose) {
        loan_write(valve@position) { |normal| replace(normal, u8(57)) }
    } else {
        loan_write(valve@position) { |early| replace(early, u8(73)) };
        return valve;
    };
    Valve { serial: previous, position: valve@position }
}

fn main() -> unit {
    let small = usize(1);
    let large = usize(8);
    let take_then = small < large;
    let take_else = large < small;
    return_then(take_then);
    return_then(take_else);
    return_else(take_then);
    return_else(take_else);
    unit
}
