fn truth_of(first: usize, second: usize) -> bool {
    let actual_bit = first == second;
    actual_bit
}
fn idle_legal(first: usize, second: usize) -> bool { first == second }

fn main() -> unit {
    let low = usize(2);
    let high = usize(3);
    truth_of(low, low);
    let second_result = truth_of(low, high);
    let second_copy = second_result;
    unit
}
