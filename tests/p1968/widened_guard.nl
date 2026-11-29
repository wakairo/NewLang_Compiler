fn press_batch(sheets: usize) -> usize {
    if (sheets < usize(17)) {
        sheets * usize(16)
    } else {
        usize(0)
    }
}

fn stamp_code(impressions: usize) -> u8 {
    if (impressions < usize(257)) {
        u8(impressions)
    } else {
        u8(91)
    }
}

fn echo_stamp(stamp: u8) -> u8 {
    let held = stamp;
    held
}

fn main() -> unit {
    let marker = usize(42);
    let chosen_sheets = if (marker < usize(42)) {
        usize(15)
    } else {
        usize(16)
    };
    let impression_count = press_batch(chosen_sheets);
    let ink = stamp_code(impression_count);
    let recalled = echo_stamp(ink);
    let recall_copy = recalled;
    let ink_copy = ink;
    return unit;
}
