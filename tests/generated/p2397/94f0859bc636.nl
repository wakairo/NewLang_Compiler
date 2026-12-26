struct Meter { dial: u8, marker: u8 }

fn snapshot(capability: ref<read,Meter>) -> Meter {
    let old = replace(capability@dial, u8(45));
    read(capability)
}
fn update(capability: ref<write,Meter>, next: u8) -> u8 {
    replace(capability@dial, next)
}
fn relay(capability: ref<write,Meter>, next: u8) -> u8 {
    let alias = capability;
    update(alias, next)
}
fn main() -> unit { unit }
