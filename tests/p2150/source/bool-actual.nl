struct Reading { lane: u8, tag: u8 }

fn project(record: Reading, permit: bool) -> u8 {
    let seen = permit;
    seen;
    let lane_copy = record@lane;
    return lane_copy;
}

fn carry(permit: bool, record: Reading) -> bool {
    let member = record@tag;
    member;
    let seen = permit;
    seen
}

fn main() -> unit {
    let original = Reading{tag: u8(53), lane: u8(218)};
    let lower = usize(7);
    let upper = usize(8);
    let allowed = lower < upper;
    let denied = upper < lower;
    let picked = project(original, allowed);
    let first = carry(allowed, original);
    let second = carry(denied, original);
    let kept_true = first;
    let kept_false = second;
    let kept_lane = original@lane;
    let kept_tag = original@tag;
    unit
}
