sum Signal { Idle, Reading(u8) }
fn observe(r: ref<read,Signal>)->u8 { match r { Idle => { u8(0) }, Reading(p) => { read(p) } } }
fn main()->unit { let a = Signal::Reading(u8(23)); let b = loan_read(a) { |r| observe(r) }; assert(b == u8(23)); unit }
