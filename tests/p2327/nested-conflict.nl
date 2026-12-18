struct Box { value: u8 }
sum Inner { Absent, Present(Box) }
sum Outer { Missing, Nested(Inner) }

fn invalid(container: Outer) -> unit {
    loan_write(container) { |root|
        match root {
            Missing => { unit },
            Nested(inner) => {
                match inner {
                    Absent => { unit },
                    Present(payload) => {
                        let old = replace(root, Outer::Missing);
                        let preserved = read(payload);
                        unit
                    },
                }
            },
        }
    }
}

fn main() -> unit { invalid(Outer::Missing) }
