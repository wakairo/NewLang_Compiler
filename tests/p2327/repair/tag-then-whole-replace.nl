struct Payload { code: u8 }
sum Packet { Empty, Active(Payload), Saved(Payload) }

fn revise(packet: Packet) -> u8 {
    loan_write(packet) { |parent|
        match parent {
            Empty => { u8(0) },
            Active(prior) => {
                let alias = parent;
                let _tag = match alias {
                    Empty => { u8(0) },
                    Active(_) => { u8(1) },
                    Saved(_) => { u8(2) },
                };
                let old = replace(alias, Packet::Active(Payload { code: u8(8) }));
                let copied = read(prior);
                copied@code
            },
            Saved(_) => { u8(1) },
        }
    }
}

fn main() -> unit {
    let result = revise(Packet::Active(Payload { code: u8(2) }));
    unit
}
