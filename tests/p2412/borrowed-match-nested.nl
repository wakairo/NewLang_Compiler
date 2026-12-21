sum Signal { Idle, Reading(u16) }
sum Report { Empty, Actual(Signal) }

fn observe(r: ref<read,Report>) -> u16 {
    let saved = r;
    match saved {
        Empty => { u16(7) },
        Actual(inner) => {
            match inner {
                Idle => { u16(11) },
                Reading(payload) => { read(payload) },
            }
        },
    }
}

fn main() -> unit {
    let report = Report::Actual(Signal::Reading(u16(503)));
    let idle = Report::Actual(Signal::Idle);
    let empty = Report::Empty;
    let actual = loan_read(report) { |r| observe(r) };
    let other = loan_read(idle) { |r| observe(r) };
    let absent = loan_read(empty) { |r| observe(r) };
    assert(actual == u16(503));
    assert(other == u16(11));
    assert(absent == u16(7));
    unit
}
