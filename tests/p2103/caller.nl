struct ParcelMeta { band: u8, service: u8 }

fn insufficient(remaining: usize, required: usize) -> bool {
    let result = remaining < required;
    return result;
}

fn main() -> unit {
    let parcel = ParcelMeta{band: u8(57), service: u8(218)};
    let extent = usize(276);
    let cursor = usize(211);
    let remaining = extent - cursor;
    let width = usize(64);
    let result = insufficient(remaining, width);
    let short = result;
    let displaced = if (short) {
        let saved_band = parcel@band;
        let saved_service = parcel@service;
        saved_band;
        saved_service;
        return unit;
    } else {
        let observed = parcel@band;
        observed;
        loan_write(parcel@band) { |cell| replace(cell, u8(132)) }
    };
    let current = parcel@band;
    let sibling = parcel@service;
    displaced;
    current;
    sibling;
    unit
}
