struct CoolingProfile { limit: u8, reserve: u8 }

fn install_limit(destination: ref<write,u8>, planned: u8) -> u8 {
    let displaced = replace(destination, planned);
    displaced
}

fn decode_setting(wire: byte) -> u8 {
    let value = u8(wire);
    let decoded = value;
    decoded
}

fn retain_payload(candidate: u8) -> u8 {
    let payload = candidate;
    payload
}

fn report_limit(received: u8) -> u8 {
    let forwarded = retain_payload(received);
    let payload = forwarded;
    return payload;
}

fn main() -> unit {
    let profile = CoolingProfile{reserve: u8(179), limit: u8(61)};
    let requested = profile@reserve;
    let displaced = loan_write(profile@limit) { |child| install_limit(child, requested) };
    let wire_old = byte(displaced);
    let decoded_old = decode_setting(wire_old);
    let report_old = report_limit(u8(61));
    let retained_old = report_old;
    let wire_current = byte(profile@limit);
    let decoded_current = decode_setting(wire_current);
    let report_current = report_limit(decoded_current);
    let retained_current = report_current;
    let reserve_copy = profile@reserve;
    let wire_reserve = byte(reserve_copy);
    let decoded_reserve = decode_setting(wire_reserve);
    let report_reserve = report_limit(decoded_reserve);
    let retained_reserve = report_reserve;
    return unit;
}
