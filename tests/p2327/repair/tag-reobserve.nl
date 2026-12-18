struct Payload { code: u8, marker: u8 }
sum Packet { Empty, Active(Payload), Saved(Payload) }

fn observe(packet: Packet) -> u8 {
    loan_read(packet) { |parent|
        match parent {
            Empty => { u8(0) },
            Active(prior) => {
                let alias = parent;
                let current = match alias {
                    Empty => { u8(1) },
                    Saved(_) => { u8(2) },
                    Active(again) => {
                        let observed = read(again);
                        observed@code
                    },
                };
                let copy = read(prior);
                assert(copy@code == current);
                assert(copy@marker == u8(13));
                current
            },
            Saved(_) => { u8(3) },
        }
    }
}

fn main() -> unit {
    let packet = Packet::Active(Payload { code: u8(17), marker: u8(13) });
    let result = observe(packet);
    assert(result == u8(17));
    unit
}
