fn scan(data: Array<Option<u8>,3>, start: usize) -> Option<u8> {
    let answer = loan_read(data) { |original|
        let window = array_span(original);
        let limit = len(window);
        let picked = loop (cursor = start) {
            if (cursor < limit) {
                let current = read(element(window, cursor));
                let decoded = match current {
                    Some(payload) => { return Option<u8>::Some(payload); },
                    None => { u8(0) },
                };
                if (decoded == u8(0)) { continue(cursor + usize(1)); } else { break decoded; }
            } else { break u8(0); }
        };
        if (picked == u8(0)) { Option<u8>::None } else { Option<u8>::Some(picked) }
    };
    answer
}

fn main() -> unit {
    let input = Array<Option<u8>,3>{Option<u8>::None, Option<u8>::Some(u8(83)), Option<u8>::Some(u8(12))};
    let result = scan(input, usize(0));
    let picked = match result { Some(payload) => { payload }, None => { u8(211) } };
    let edge = scan(input, usize(3));
    let fallback = match edge { Some(payload) => { payload }, None => { u8(211) } };
    assert(picked == u8(83));
    assert(fallback == u8(211));
    unit
}
