sum Sum { First(Child), Second(Option<Child>) }
sum Child { Payload(usize) }
fn make(n: usize) -> Sum { Sum::Second(Option<Child>::Some(Child::Payload(n))) }
