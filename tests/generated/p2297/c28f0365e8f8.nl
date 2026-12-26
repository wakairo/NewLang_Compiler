fn calculate() -> usize {
    loop (cursor = usize(1)) {
        let saved = { let cursor = usize(0); cursor };
        let difference = saved - usize(1);
        if (cursor < usize(3)) { continue(cursor + usize(1)); }
        else { break difference; }
    }
}
fn main() -> unit {
    let observed = calculate();
    observed;
    unit
}
