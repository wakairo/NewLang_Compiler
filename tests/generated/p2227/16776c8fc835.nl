struct Frame { length: u16, flags: u8 }

fn set_length(slot: ref<write,u16>, marker: u8, next: u16) -> u16 {
    marker;
    let old = replace(slot, next);
    return old;
}

fn prepare(copy: Frame, marker: u8, count: u16, keep: Frame) -> Frame {
    let old = loan_write(copy@length) { |slot| set_length(slot, marker, count) };
    let next = copy@length;
    let other = keep@length;
    let flag = keep@flags;
    Frame{flags: flag, length: old}
}
fn main() -> unit {
    let original = Frame{flags: u8(211), length: u16(300)};
    let delivered = prepare(original, u8(27), u16(65536), original);
    let old = delivered@length;
    let intact = original@length;
    let flag = delivered@flags;
    unit
}
