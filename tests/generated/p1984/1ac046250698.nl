struct ReportFrame { level: u8, marker: u8 }

fn read_local() -> u8 {
    let original = ReportFrame{marker: u8(197), level: u8(58)};
    let nearby = original@marker;
    return u8(58);
}

fn main() -> unit {
    let report = read_local();
    let consumed = report;
    return unit;
}
