
fn sample(value: Option<u8>) -> u8 {
    match value {
        Some(payload) => { payload },
        None => { u8(47) },
    }
}

fn observe(input: ref<read,Option<u8>>) -> Option<u8> { read(input) }
fn revise(output: ref<write,Option<u8>>, value: Option<u8>) -> Option<u8> { replace(output, value) }

fn main() -> unit {
    let input = Option<u8>::Some(u8(23));
    let independent = Option<u8>::Some(u8(23));
    let seen = loan_read(input) { |r| observe(r) };
    let old = loan_write(input) { |w| revise(w, Option<u8>::None) };
    let current = loan_read(input) { |r| observe(r) };
    let seen_value = sample(seen);
    let old_value = sample(old);
    let current_value = sample(current);
    let independent_value = sample(independent);
    assert(seen_value == u8(23));
    assert(old_value == u8(23));
    assert(current_value == u8(47));
    assert(independent_value == u8(23));
    unit
}
