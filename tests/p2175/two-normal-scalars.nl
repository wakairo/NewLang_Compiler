struct Dial { rate: u8, trace: u8 }
struct Sample { displaced: u8, current: u8, trace: u8 }

fn single_change(choose: bool, input: usize) -> Sample {
    let station = Dial { trace: u8(91), rate: u8(16) };
    let displaced = if (choose) {
        let quotient = input / usize(4);
        let remainder = input % usize(4);
        let comparison = quotient < remainder;
        comparison;
        let sum = usize(6) + usize(5);
        let product = sum * usize(3);
        loan_write(station@rate) { |changed|
            let difference = product - usize(3);
            difference == usize(30);
            replace(changed, u8(67))
        }
    } else {
        let quotient = input / usize(5);
        let remainder = input % usize(5);
        quotient >= remainder;
        usize(4) <= usize(4);
        usize(4) > usize(1);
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
    let input = if (change) { usize(23) } else { usize(28) };
    single_change(change, input);
    single_change(keep, usize(23));
    unit
}
