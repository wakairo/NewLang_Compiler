sum Reading { Empty, Fresh(usize), Cached(usize) }
sum Other { Different }
fn bad(x: Reading) -> usize { match x { Empty => { usize(0) }, Fresh(n) => { n }, Different => { usize(1) }, } }
