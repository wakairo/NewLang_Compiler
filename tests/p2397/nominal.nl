struct Meter { dial: u8, marker: u8 }

fn snapshot(capability: ref<read,Meter>) -> Meter {
    read(capability)
}
fn update(capability: ref<write,Meter>, next: u8) -> u8 {
    replace(capability@dial, next)
}
fn relay(capability: ref<write,Meter>, next: u8) -> u8 {
    let alias = capability;
    update(alias, next)
}
fn main() -> unit {
    let target = Meter { dial: u8(29), marker: u8(83) };
    let sibling = Meter { dial: u8(19), marker: u8(92) };
    let initial = loan_read(target) { |r| snapshot(r) };
    let previous = loan_write(target) { |w| relay(w, u8(53)) };
    let observed = loan_write(target) { |r| snapshot(r) };
    assert(initial@dial == u8(29));
    assert(previous == u8(29));
    assert(observed@dial == u8(53));
    assert(observed@marker == u8(83));
    assert(target@dial == u8(53));
    assert(sibling@dial == u8(19));
    assert(sibling@marker == u8(92));
    unit
}
