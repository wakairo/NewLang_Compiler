fn select_value(ready: bool, good: usize, bad: u8) -> Result<usize, u8> {
    if (ready) {
        Result<usize, u8>::Ok(good)
    } else {
        Result<usize, u8>::Err(bad)
    }
}

fn acknowledge(payload: usize) -> usize {
    payload
}

fn deliver(ready: bool, first: usize, second: u8) -> Result<usize, u8> {
    let incoming = select_value(ready, first, second);
    let success = match incoming {
        Err(failure) => { return Result<usize, u8>::Err(failure); },
        Ok(actual) => { actual },
    };
    let completed = acknowledge(success);
    Result<usize, u8>::Ok(completed)
}

fn main() -> unit {
    let ready = usize(4) < usize(2);
    let first = usize(301);
    let second = u8(91);
    let received = deliver(ready, first, second);
    match received {
        Err(error) => { let reported = error; unit },
        Ok(value) => { let accepted = value; unit },
    };
    unit
}
