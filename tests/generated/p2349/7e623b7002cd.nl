sum Other { Present(u8), End }
fn take_octet(packet: Octet) -> Octet { packet }
sum Octet { Present(u8), End }
fn classify(octet: u8) -> Octet {
    if (octet == u8(249)) { Octet::End } else { Octet::Present(octet) }
}

fn receive(bytes: Array<u8,2>) -> u8 {
    let result = loan_read(bytes) { |root|
        let view = array_span(root);
        let octet = read(element(view, usize(1)));
        let packet = take_octet(Other::Present(octet));
        match packet {
            Present(payload) => { payload },
            End => { u8(83) },
        }
    };
    result
}

fn main() -> unit {
    let payload = receive(Array<u8,2>{u8(9),u8(173)});
    let terminal = receive(Array<u8,2>{u8(9),u8(249)});
    assert(payload == u8(173));
    assert(terminal == u8(83));
    unit
}
