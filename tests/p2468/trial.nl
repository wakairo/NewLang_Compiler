fn main() -> unit {
    let result = try_allocate_one<u8>();
    let relocated = result;
    let dispatched = relocated;
    match dispatched {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            deallocate(allocation, raw)
        },
    }
}
