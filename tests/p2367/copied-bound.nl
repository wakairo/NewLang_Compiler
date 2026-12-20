fn read_at(input: Array<u8,8>, used: usize, cursor: usize) -> u8 {
    loan_read(input) { |root|
        let view = array_span(root);
        let length = len(view);
        let limit = used;
        let index = cursor;
        if (index < limit && used <= length) {
            let item = element(view, cursor);
            read(item)
        } else { u8(0) }
    }
}
fn main() -> unit { let a = Array<u8,8>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6),u8(7),u8(8)}; let r = read_at(a, usize(3), usize(2)); assert(r == u8(3)); unit }
