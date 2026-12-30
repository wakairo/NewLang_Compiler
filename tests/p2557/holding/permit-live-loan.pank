sum Permit { Absent, Ready(LifetimeDomain), }

fn finish_permit(t: Permit) -> unit {
    match t {
        Absent => { unit },
        Ready(scope) => { finalize_domain(scope) },
    }
}

fn main() -> unit {
    let life = lifetime_domain();
    loan_read(life) { |stable| finish_permit(Permit::Ready(life)) };
}
