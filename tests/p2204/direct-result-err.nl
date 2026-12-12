fn parse_batch(ready: bool, good: usize, bad: u8) -> Result<usize, u8> {
    if (ready) {
        Result<usize, u8>::Ok(good)
    } else {
        Result<usize, u8>::Err(bad)
    }
}

fn take_success(payload: Result<usize, u8>) -> Result<usize, u8> {
    payload
}

fn finish_batch(ready: bool, first: usize, second: u8) -> Result<usize, u8> {
    let success = match parse_batch(ready, first, second) {
        Err(failure) => { let saved = failure; return Result<usize, u8>::Err(saved); },
        Ok(actual) => { Result<usize, u8>::Ok(actual) },
    };
    take_success(success)
}

fn main() -> unit {
    let ready = usize(4) < usize(2);
    let first = usize(613);
    let second = u8(47);
    let received = finish_batch(ready, first, second);
    match received {
        Err(error) => { let reported = error; unit },
        Ok(value) => { let accepted = value; unit },
    };
    unit
}
