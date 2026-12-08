struct Lever { state: u8, neighbor: u8 }

fn closed_exit(choose: bool) -> u8 {
    let lever = Lever { neighbor: u8(95), state: u8(12) };
    if (choose) {
        loan_write(lever@state) { |open| replace(open, u8(79)) };
        return lever@state;
    } else {
        loan_write(lever@state) { |close| replace(close, u8(88)) };
        return lever@state;
    }
}

fn main() -> unit {
    let small = usize(1);
    let large = usize(4);
    let take_then = small < large;
    let take_else = large < small;
    closed_exit(take_then);
    closed_exit(take_else);
    unit
}
