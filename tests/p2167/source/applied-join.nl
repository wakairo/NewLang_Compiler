struct Slot<A> { payload: A, tag: u8 }
fn keep(input: Slot<usize>) -> Slot<usize> {
    input
}
fn select(input: Slot<usize>, cutoff: usize, take_input: bool) -> Slot<usize> {
    keep(if (take_input) { input } else { Slot<usize> { tag: u8(37), payload: cutoff } })
}
fn main() -> unit {
    let yes = usize(11) <= usize(17);
    let no = usize(17) <= usize(11);
    let prior = Slot<usize> { tag: u8(23), payload: usize(101) };
    let Slot<usize> { payload, tag } = select(prior, usize(271), yes);
    let picked = select(prior, usize(911), no);
    let chosen = picked@payload;
    let chosen_tag = picked@tag;
    let original = prior@payload;
    unit
}
