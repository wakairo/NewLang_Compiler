fn power(base: u32, exponent: u32) -> u32 {
    loop (left = exponent, result = u32(1), square = base % u32(1000)) {
        if (left == u32(0)) { break result; } else { };
        let next = if (left % u32(2) == u32(1)) { result * square % u32(1000) } else { result };
        continue(left / u32(2), next, square * square % u32(1000));
    }
}
fn main() -> unit {
    let got = power(u32(2), u32(10));
    assert(got == u32(24));
    let got2 = power(u32(4294967295), u32(2));
    assert(got2 == u32(25));
    unit
}
