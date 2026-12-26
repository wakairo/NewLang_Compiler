struct DialReading { band: u8, gain: u8 }

fn capture() -> u8 {
    let raw_band = u8(219);
    let packed_band = byte(raw_band);
    let raw_gain = u8(37);
    let packed_gain = byte(raw_gain);
    let opened_band = u8(packed_band);
    let opened_gain = u8(packed_gain);
    let sample = DialReading{band: opened_band, gain: opened_gain};
    let other = sample@band;
    let chosen = sample@gain;
    let report = chosen;
    return packed_gain;
}

fn main() -> unit {
    let delivered = capture();
    let published = delivered;
    return unit;
}
