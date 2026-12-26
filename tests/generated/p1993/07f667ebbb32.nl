struct SampleFrame { level: u8, fallback: u8 }
fn keep_byte(value: u8) -> u8 {
    let copy = value;
    copy
}
fn report_byte(value: u8) -> u8 {
    let incoming = value;
    let routed = unregistered(incoming);
    let report = routed;
    return report;
}
fn main() -> unit {
    let frame = SampleFrame{fallback: u8(188), level: u8(53)};
    let selected = frame@level;
    let received = report_byte(selected);
    let result = received;
    let neighbor = frame@fallback;
    let kept = selected;
    return unit;
}
