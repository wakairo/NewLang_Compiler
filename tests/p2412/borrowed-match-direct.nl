sum Signal { Idle, Reading(u8) }
fn main()->unit { let a = Signal::Reading(u8(23)); let b = loan_read(a) { |r| match r { Idle => { u8(0) }, Reading(p) => { read(p) } } }; assert(b == u8(23)); unit }
