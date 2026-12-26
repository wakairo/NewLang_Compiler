sum Signal { Idle, Reading(u8), Other }
fn main() -> unit {
    let value = Signal::Idle;
    loan_read(value) { |input| match input { Idle => { return unit; }, Reading(_) => { unit }, Other => { unit }, } };
    unit
}
