struct Out { pos: usize, bad: bool }
fn put(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { let p = read(q@pos); if (p < len(d)) { store(element(d, p), v); store(q@pos, p + usize(1)) } else { store(q@bad, true) } }
fn two(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { put(d, q, v); put(d, q, v); put(d, q, v) }
fn four(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { two(d, q, v); two(d, q, v); two(d, q, v) }
fn eight(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { four(d, q, v); four(d, q, v); four(d, q, v) }
fn field(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { eight(d, q, v); eight(d, q, v); eight(d, q, v) }
fn record(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { field(d, q, v); field(d, q, v); field(d, q, v) }
export(c) fn go(nonnull d: span<write,u8>, v: u8) -> bool { let o = Out { pos: usize(0), bad: false }; loan_write(o) { |q| record(d, q, v) }; let Out { pos, bad } = o; bad }
fn main() -> unit { unit }
