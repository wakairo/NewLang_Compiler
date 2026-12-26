fn s(a: ref<write, Array<u8, 3>>, b: ref<write, Array<u8, 3>>, i: usize, x: u8) -> u8 { let t = array_span(a); let v = array_span(b); store(element(t, usize(0)), u8(2)); store(element(v, usize(0)), u8(2)); if (i < usize(3)) { let o = replace(element(t, i), x); u8(8) / o } else { u8(0) } }
fn main() -> unit { unit }
