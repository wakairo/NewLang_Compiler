struct Reading { data: usize }
struct Snapshot { reading: Reading }
struct Owner { life: LifetimeDomain, snapshot: Snapshot }
struct Cursor { index: usize, previous: usize }

fn main() -> unit {
    let initial = Owner {
        life: lifetime_domain(), snapshot: Snapshot { reading: Reading { data: usize(0) } },
    };
    let final = loop (owner = initial, cursor = Cursor { index: usize(0), previous: usize(0) }) {
        let Owner { life, snapshot } = owner;
        let prior = snapshot@reading;
        if (cursor@index < usize(3)) {
            let next = Snapshot { reading: Reading { data: cursor@index } };
            continue(Owner { life: life, snapshot: next },
                     Cursor { index: cursor@index + usize(1), previous: prior@data });
        } else {
            assert(cursor@previous == usize(1));
            break Owner { life: life, snapshot: snapshot };
        }
    };
    let Owner { life, snapshot } = final;
    let observed = snapshot@reading;
    assert(observed@data == usize(2));
    finalize_domain(life)
}
