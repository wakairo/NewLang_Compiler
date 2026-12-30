sum Permit { Absent, Ready(LifetimeDomain), }

fn finish_permit(t: Permit) -> unit {
    match t {
        Absent => { unit },
        Ready(scope) => { finalize_domain(scope) },
    }
}

fn main() -> unit {
    match try_allocate_one<u8>() {
        None => { finish_permit(Permit::Absent) },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let slot = into_slot<u8>(raw);
            let life = lifetime_domain();
            let pointer = loan_read(life) { |stable| initialize(slot, u8(1), stable) };
            finish_permit(Permit::Ready(life))
        },
    }
}
