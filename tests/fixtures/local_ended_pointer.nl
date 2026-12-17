fn main()->unit{let x=u8(7);let p=loan_read(x){|r|let y=u8(9);let q=loan_read(y){|s|ptr_from_ref(s)};q};unit}
