fn main() -> unit {
    let source = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::Some(u8(39)),
        Option<u8>::None, Option<u8>::None
    };
    let copy = source;
    let argument = u8(91);
    let array_element = u8(55);
    let called = array_element(argument, {
        loan_write(argument) { |target| store(target, u8(7)) };
        u8(0)
    });
    let old = loan_write(copy) { |root|
        let slot = subspan(array_span(root), usize(1), usize(1));
        replace(element(slot, usize(0)), Option<u8>::Some(u8(73)))
    };
    let current = loan_read(copy) { |root| read(element(array_span(root), usize(1))) };
    let sibling = loan_read(copy) { |root| read(element(array_span(root), usize(0))) };
    let prior = loan_read(source) { |root| read(element(array_span(root), usize(1))) };
    let was = match old { None => { u8(0) }, Some(x) => { x } };
    let now = match current { None => { u8(0) }, Some(x) => { x } };
    let other = match sibling { None => { u8(12) }, Some(x) => { x } };
    let unchanged = match prior { None => { u8(0) }, Some(x) => { x } };
    assert(called == u8(91));
    assert(argument == u8(7));
    assert(was == u8(39));
    assert(now == u8(73));
    assert(other == u8(12));
    assert(unchanged == u8(39));
    unit
}

fn array_element(first: u8, effect: u8) -> u8 {
    effect;
    first
}
