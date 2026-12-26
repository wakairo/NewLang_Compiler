fn echo(x:u8)->u8{x} fn relay(y:u8)->u8{echo(unit)} fn main()->unit{relay(u8(9));unit}
