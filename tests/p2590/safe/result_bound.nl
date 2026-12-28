fn checked(n: usize) -> Result<usize,u8> { if (n > usize(100)) { return Result<usize,u8>::Err(u8(1)); } else { }; Result<usize,u8>::Ok(n) }
fn half(n: usize) -> usize { match checked(n) { Ok(v) => { usize(200) - v }, Err(e) => { usize(0) } } }
fn main() -> unit {
    let got = half(usize(30));
    assert(got == usize(170));
    let got2 = half(usize(300));
    assert(got2 == usize(0));
    unit
}
