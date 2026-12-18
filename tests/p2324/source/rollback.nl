sum Envelope { Empty, Data(Leaf) }
sum Leaf { Value(usize) }

fn main() -> unit {
    let initial = Envelope::Data(Leaf::Value(usize(47)));
    let copied = initial;
    let result = match copied {
        Empty => { usize(0) },
        Data(leaf) => { match leaf { Value(n) => { n }, } },
    };
    assert(result == usize(47));
    unit
}
