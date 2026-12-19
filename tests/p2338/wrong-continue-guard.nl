fn count(n: u32, alt: u32) -> u32 {
    loop (i = u32(0)) {
        if (i < n) {
            if (i == u32(0)) { continue(i + u32(1)); }
            else { continue(alt + u32(1)); }
        } else { break i; }
    }
}
fn main() -> unit { unit }
