fn calculate() -> usize {
    loop (needle = usize(1), observer = unit) {
        if (needle == usize(1)) { continue(usize(3), unit); }
        else { break needle; }
    }
}
fn main() -> unit {
    let observed = calculate();
    observed;
    unit
}
