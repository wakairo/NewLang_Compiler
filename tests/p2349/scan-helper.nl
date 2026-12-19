sum Octet { Present(u8), End }
struct Outcome { cursor: usize, payload: u8, status: u8 }
fn classify(octet: u8) -> Octet {
    if (octet == u8(249)) { Octet::End } else { Octet::Present(octet) }
}
fn decode(bytes: Array<u8,4>, cursor: usize) -> Outcome {
    let result = loan_read(bytes) { |root|
        let window = array_span(root);
        let limit = len(window);
        let scan = loop (offset = cursor) {
            if (offset < limit) {
                let tag = read(element(window, offset));
                if (tag == u8(0)) { continue(offset + usize(1)); }
                else { break offset; }
            } else { break offset; }
        };
        if (scan < limit) {
            let octet = read(element(window, scan));
            let packet = classify(octet);
            match packet {
                Present(payload) => {
                    let next = scan + usize(1);
                    Outcome{cursor: next, payload: payload, status: u8(1)}
                },
                End => { Outcome{cursor: scan, payload: u8(0), status: u8(2)} },
            }
        } else {
            Outcome{cursor: scan, payload: u8(0), status: u8(0)}
        }
    };
    result
}

fn main() -> unit {
    let bytes = Array<u8,4>{u8(0),u8(173),u8(249),u8(61)};
    let first = decode(bytes, usize(0));
    let short = decode(bytes, usize(4));
    let end = decode(bytes, usize(2));
    let last = decode(bytes, usize(3));
    assert(first@cursor == usize(2));
    assert(first@payload == u8(173));
    assert(first@status == u8(1));
    assert(short@cursor == usize(4));
    assert(short@payload == u8(0));
    assert(short@status == u8(0));
    assert(end@cursor == usize(2));
    assert(end@payload == u8(0));
    assert(end@status == u8(2));
    assert(last@cursor == usize(4));
    assert(last@payload == u8(61));
    assert(last@status == u8(1));
    unit
}
