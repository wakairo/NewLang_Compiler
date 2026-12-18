struct Payload { code: u8 }
sum Packet { Empty, Active(Payload), Saved(Payload) }

fn main() -> unit {
    let packet = Packet::Active(Payload { code: u8(2) });
    loan_write(packet) { |parent|
        match parent {
            Empty => { unit },
            Saved(_) => { unit },
            Active(prior) => {
                let alias = parent;
                let tag = match alias {
                    Empty => { u8(0) },
                    Active(_) => { u8(1) },
                    Saved(_) => { u8(2) },
                };
                assert(tag == u8(1));
                store(alias, Packet::Saved(Payload { code: u8(8) }));
                let copied = read(prior);
                assert(copied@code == u8(2));
                unit
            },
        }
    };
    unit
}
