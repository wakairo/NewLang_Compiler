struct Tag<K> { label: u8, payload: K }
struct Recorded { slot: Tag<usize> }
fn update(source: Tag<usize>, next: usize) -> Recorded {
    let old = loan_write(source@payload) { |w| replace(w, next) };
    let changed = source@payload;
    let record = Recorded { slot: Tag<usize> { payload: changed, label: source@label } };
    record
}
fn main() -> unit {
    let device = Tag<usize> { label: u8(17), payload: usize(4097) };
    let Recorded { slot } = update(device, usize(7729));
    let Tag<usize> { payload, label } = slot;
    let original = device@payload;
    unit
}
