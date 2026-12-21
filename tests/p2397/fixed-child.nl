struct Reading { amount: u16, quality: u8 }
struct Frame { sample: Reading, sequence: u8 }

fn capture(r: ref<read,Reading>) -> Reading { read(r) }
fn exchange(w: ref<write,Reading>, next: Reading) -> Reading { replace(w, next) }

fn read_sample(r: ref<read,Frame>) -> Reading { capture(r@sample) }
fn update_sample(w: ref<write,Frame>, next: Reading) -> Reading {
    exchange(w@sample, next)
}
fn main() -> unit {
    let frame = Frame { sample: Reading { amount: u16(513), quality: u8(17) },
                        sequence: u8(71) };
    let middle = Reading { amount: u16(631), quality: u8(29) };
    let next = Reading { amount: u16(747), quality: u8(43) };
    let initial = loan_read(frame) { |r| capture(r@sample) };
    let old = loan_write(frame@sample) { |w| exchange(w, middle) };
    let previous = loan_write(frame) { |w| update_sample(w, next) };
    let current = loan_read(frame) { |r| read_sample(r) };
    let reread = loan_write(frame) { |w| capture(w@sample) };
    assert(initial@amount == u16(513));
    assert(initial@quality == u8(17));
    assert(old@amount == u16(513));
    assert(previous@amount == u16(631));
    assert(previous@quality == u8(29));
    assert(current@amount == u16(747));
    assert(current@quality == u8(43));
    assert(reread@amount == u16(747));
    assert(frame@sequence == u8(71));
    unit
}
