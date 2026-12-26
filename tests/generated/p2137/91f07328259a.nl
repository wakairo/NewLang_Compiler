fn echo(x:u8)->u8{x} fn relay(y:u8)->u8{echo(y)} fn main()->unit{relay(u8(256));unit}
