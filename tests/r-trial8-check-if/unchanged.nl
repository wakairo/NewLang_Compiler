struct Dial { rate: u8, trace: u8 }

fn stable_path(choose: bool) -> u8 {
    let station = Dial { rate: u8(23), trace: u8(83) };
    let carried = if (choose) {
        station@rate
    } else {
        station@rate
    };
    let trace = station@trace;
    trace;
    carried
}

fn main() -> unit {
    let small = usize(4);
    let large = usize(10);
    let choose = small < large;
    stable_path(choose);
    unit
}
