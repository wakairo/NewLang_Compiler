struct Payload { code: u8 }
sum Packet { Empty, Active(Payload), Saved(Payload) }

fn revise(packet: Packet) -> u8 {
    loan_write(packet) { |parent|
        match parent {
            Empty => { u8(0) },
            Active(prior) => {
                let prior_copy = read(prior);
                assert(prior_copy@code == u8(2));
                match parent {
                    Empty => { unit },
                    Saved(_) => { unit },
                    Active(again) => {
                        store(again, Payload { code: u8(8) });
                        unit
                    },
                };
                let updated = read(prior);
                updated@code
            },
            Saved(_) => { u8(1) },
        }
    }
}

fn main() -> unit {
    let result = revise(Packet::Active(Payload { code: u8(2) }));
    assert(result == u8(8));
    unit
}
