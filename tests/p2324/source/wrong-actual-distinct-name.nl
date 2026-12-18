sum Reading { Empty, Fresh(usize), Cached(usize) }
sum Other { Empty, Fresh(usize), Cached(usize) }
fn accept_reading(x: Reading) -> Reading { x }
fn main() -> unit { let got = accept_reading(Other::Empty); unit }
