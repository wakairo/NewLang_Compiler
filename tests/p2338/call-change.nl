fn set(dest: ref<write,u32>, value: u32) -> unit {
    store(dest, value);
    unit
}
fn bad(i: u32, n: u32, fresh: u32) -> u32 {
    let local = i;
    if (local < n) {
        loan_write(local) { |target| set(target, fresh) };
        local + u32(1)
    } else { local }
}
fn main() -> unit { unit }
