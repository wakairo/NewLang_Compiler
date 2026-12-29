struct Node { next: Option<ptr<Node>>, previous: Option<ptr<Node>>, key: u8 }
struct Owner { original: ptr<Node>, capacity: Allocation, life: LifetimeDomain }
sum Holding { Empty, Held(Owner), }

fn deposit(sink: ref<write,Holding>, owner: Owner) -> Holding {
    replace(sink, Holding::Held(owner))
}

fn empty_or_end(value: Holding) -> u8 {
    match value {
        Empty => { u8(0) },
        Held(owner) => { u8(1) },
    }
}
fn main() -> unit { unit }
