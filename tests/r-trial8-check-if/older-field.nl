struct Dial { rate: u8, trace: u8 }

fn main() -> unit {
    let station = Dial { trace: u8(58), rate: u8(13) };
    let previous = loan_write(station@rate) { |rate_slot| replace(rate_slot, u8(71)) };
    loan_write(station@trace) { |trace_slot| replace(trace_slot, previous) };
    let sampled_rate = station@rate;
    let sampled_trace = station@trace;
    sampled_rate;
    sampled_trace;
    unit
}
