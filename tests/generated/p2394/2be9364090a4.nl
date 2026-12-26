sum Signal { Idle, Reading(u8), Other }
fn main() -> unit {
    let value = Signal::Reading(u8(5));
    let other = u8(3);
    let seen = loan_read(value) { |input|
        let kept = loop (index = usize(0)) {
            match input { Idle => { continue(index); }, Reading(held) => { break held; }, Other => { continue(index); }, }
        };
        read(kept)
    };
    unit
}
