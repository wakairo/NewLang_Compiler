sum Reading { Empty, Fresh(usize), Cached(usize) }
fn bad(x: Reading) -> usize { match x { Empty => { usize(0) }, Fresh(n) => { n }, Fresh(p) => { p }, } }
