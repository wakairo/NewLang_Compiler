fn main() -> unit {
    let out = loop (i = i32(0)) {
        if (i < i32(1)) { break i; } else { break i64(2); }
    };
    unit
}
