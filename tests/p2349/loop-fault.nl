fn scan(input: Array<Option<u8>,2>) -> u8 {
    loan_read(input) { |root|
        let view = array_span(root);
        loop (index = usize(0)) {
            if (index < len(view)) {
                let picked = match read(element(view, index)) {
                    Some(payload) => { payload },
                    None => { u8(0) },
                };
                if (picked == u8(0)) { continue(index + usize(1)); } else { break picked; }
            } else { break u8(0); }
        }
    }
}

fn main() -> unit {
    let value = scan(Array<Option<u8>,2>{Option<u8>::None, Option<u8>::Some(u8(83))});
    assert(value == u8(83));
    unit
}
