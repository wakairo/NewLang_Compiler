fn sum(input: Array<u8,4>) -> u32 {
    loan_read(input) { |root|
        let view = array_span(root);
        loop (i = usize(0), acc = u32(0)) {
            if (i < len(view)) { continue(i + usize(1), acc + u32(read(element(view, i)))); } else { break acc; }
        }
    }
}
fn wrap_sum(input: Array<u8,4>) -> u32 { sum(input) }
fn main() -> unit { let a = Array<u8,4>{u8(1),u8(2),u8(3),u8(4)}; let r = wrap_sum(a); assert(r == u32(10)); unit }
