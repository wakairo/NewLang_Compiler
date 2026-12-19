fn main() -> unit {
    let initial = Option<u8>::Some(u8(17));
    let original = Array<Option<u8>,4>{
        initial, Option<u8>::None, Option<u8>::Some(u8(61)), Option<u8>::None
    };
    let copy = original;
    let old = loan_write(copy) { |parent|
        let tail = subspan(array_span(parent), usize(2), usize(1));
        replace(element(tail, usize(0)), Option<u8>::Some(u8(73)))
    };
    let current = loan_read(copy) { |parent| read(element(array_span(parent), usize(2))) };
    let sibling = loan_read(copy) { |parent| read(element(array_span(parent), usize(0))) };
    let prior = loan_read(original) { |parent| read(element(array_span(parent), usize(2))) };
    let was = match old { None => { u8(0) }, Some(x) => { x } };
    let now = match current { None => { u8(0) }, Some(x) => { x } };
    let other = match sibling { None => { u8(0) }, Some(x) => { x } };
    let kept = match prior { None => { u8(0) }, Some(x) => { x } };
    assert(was == u8(61));
    assert(now == u8(73));
    assert(other == u8(17));
    assert(kept == u8(61));
    unit
}
