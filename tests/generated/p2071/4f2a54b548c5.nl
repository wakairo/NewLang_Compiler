fn retain_ready(ready: bool) -> bool {
    let retained = ready;
    retained
}

fn main() -> unit {
    let ready = usize(7) < usize(19);
    let retain_ready = ready;
    let answer = retain_ready(ready);
    let decision = answer;
    let selected = if (decision) { u8(164) } else { u8(53) };
    let observed = selected;
    let retained = ready;
    unit
}
