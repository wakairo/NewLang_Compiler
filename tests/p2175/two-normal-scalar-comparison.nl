struct Dial { rate: u8, trace: u8 }
struct Sample { displaced: u8, current: u8, trace: u8 }

fn single_change(choose: bool) -> Sample {
    let station = Dial { trace: u8(91), rate: u8(16) };
    let displaced = if (choose) {
        usize(1) < usize(4);
        loan_write(station@rate) { |changed| replace(changed, u8(67)) }
    } else {
        station@rate
    };
    let current = station@rate;
    Sample { trace: station@trace, current: current, displaced: displaced }
}

fn main() -> unit {
    let small = usize(2);
    let large = usize(9);
    let change = small < large;
    let keep = large < small;
    single_change(change);
    single_change(keep);
    unit
}
