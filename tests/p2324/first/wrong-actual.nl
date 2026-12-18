sum Reading { Empty, Fresh(usize), Cached(usize) }
sum Other { Empty, Fresh(usize), Cached(usize) }
fn take(x: Reading) -> Reading { x }
fn main() -> unit { let got = take(Other::Empty); unit }
