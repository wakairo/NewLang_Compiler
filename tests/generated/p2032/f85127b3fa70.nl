struct SampleSettings { limit: u8, quality: u8 }

fn program_limit(slot: ref<write,u8>, desired: u8) -> u8 {
    let saved = replace(slot, u8(167));
    saved
}

fn inspect(encoded: byte) -> u8 {
    let restored = u8(encoded);
    let delivered = restored;
    delivered
}

fn main() -> unit {
    let settings = SampleSettings{quality: u8(233), limit: u8(41)};
    let requested = u8(167);
    let displaced = loan_write(settings@limit) { |permit| program_limit(permit, requested) };
    let current = settings@limit;
    let neighbor = settings@quality;
    let previous = displaced;
    let wire_current = byte(current);
    let report_current = inspect(wire_current);
    let retained_current = report_current;
    return unit;
}
