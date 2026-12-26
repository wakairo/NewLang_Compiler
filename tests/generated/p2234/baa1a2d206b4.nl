struct SerialPlan { divider: usize, parity: u8 }
struct RateRequest { clock: usize, rate: usize }
struct SerialStage { plan: SerialPlan, status: u8, ticket: usize }

fn stage_rate(plan: SerialPlan, requested: RateRequest, drained: bool, ticket: usize) -> SerialStage {
    let rate = requested@rate;
    let status = if (drained) {
        let clock = requested@clock;
        let divider = clock / rate;
        loan_write(plan@divider) { |w|
            replace(w, divider);
            unit
        };
        u8(0)
    } else {
        u8(1)
    };
    SerialStage { plan: plan, status: status, ticket: ticket }
}

fn main() -> unit {
    let current = SerialPlan { divider: usize(625), parity: u8(2) };
    let valid = RateRequest { clock: usize(62400), rate: usize(200) };
    let invalid = RateRequest { clock: usize(62400), rate: usize(0) };
    let drained = usize(0) < usize(1);
    let busy = usize(1) < usize(0);
    let staged = stage_rate(current, valid, drained, usize(41));
    let held = stage_rate(current, valid, busy, usize(42));
    let rejected = stage_rate(current, invalid, drained, usize(43));
    let live_divider = current@divider;
    staged;
    held;
    rejected;
    live_divider;
    unit
}
