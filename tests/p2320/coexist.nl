fn narrow(input: Option<u8>) -> Result<u8, usize> {
    match input {
        Some(value) => { Result<u8, usize>::Ok(value) },
        None => { Result<u8, usize>::Err(usize(31)) },
    }
}

fn wide(input: Result<u8, usize>) -> Option<usize> {
    match input {
        Err(value) => { Option<usize>::Some(value) },
        Ok(_) => { Option<usize>::None },
    }
}

fn main() -> unit {
    let first = wide(narrow(Option<u8>::None));
    let second = wide(narrow(Option<u8>::Some(u8(23))));
    let carried = match first {
        Some(value) => { value },
        None => { usize(41) },
    };
    let fallback = match second {
        None => { usize(57) },
        Some(value) => { value },
    };
    assert(carried == usize(31));
    assert(fallback == usize(57));
    unit
}
