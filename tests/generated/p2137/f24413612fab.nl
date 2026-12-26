fn echo(x:LifetimeDomain)->LifetimeDomain{x} fn main()->unit{let x=u8(9);let d=lifetime_domain(x);let out=echo(d);unit}
