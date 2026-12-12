fn select_value(ready: bool, good: u8, bad: u8) -> Result<u8, u8> {
    if (ready) {
        Result<u8, u8>::Ok(good)
    } else {
        Result<u8, u8>::Err(bad)
    }
}

fn acknowledge(payload: u8) -> u8 {
    payload
}

fn deliver(ready: bool, first: u8, second: u8) -> Result<u8, u8> {
    let incoming = select_value(ready, first, second);
    let success = match incoming {
        Ok(actual) => { actual },
        Err(failure) => { return Result<u8, u8>::Err(failure); },
    };
    let completed = acknowledge(success);
    Result<u8, u8>::Ok(completed)
}

fn main() -> unit {
    let ready = usize(1) < usize(2);
    let first = u8(37);
    let second = u8(91);
    let received = deliver(ready, first, second);
    match received {
        Ok(value) => { let accepted = value; unit },
        Err(error) => { let reported = error; unit },
    };
    unit
}
