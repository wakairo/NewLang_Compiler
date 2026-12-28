fn pick(a: usize, b: usize, c: bool) -> usize { if (c) { return a; } else { }; if (b > a) { return b; } else { }; let d = a / usize(2); d }
fn use_it(a: usize, b: usize, c: bool) -> usize { if (a > usize(50) || b > usize(60)) { return usize(0); } else { }; usize(60) - pick(a, b, c) }
fn main() -> unit {
    let got = use_it(usize(9), usize(4), false);
    assert(got == usize(56));
    let got2 = use_it(usize(9), usize(40), false);
    assert(got2 == usize(20));
    unit
}
