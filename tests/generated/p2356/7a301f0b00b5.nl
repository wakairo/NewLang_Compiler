struct Ledger { count: usize, signature: u16, flags: u8 }
struct Sample { sample: u16, sequence: u8 }

fn main() -> unit {
    match try_allocate_one<Ledger>() {
        None => { unit },
        Some(ledger_grant) => {
            let OneBacking { allocation, raw } = ledger_grant;
            let ledger_owner = allocation;
            let ledger_slot = into_slot<Ledger>(raw);
            let ledger_domain = lifetime_domain();
            let ledger = loan_read(ledger_domain) { |stable|
                initialize(ledger_slot, Ledger { count: usize(11), signature: u16(313), flags: u8(29) }, stable)
            };
            let ledger_alias = ledger;
            match try_allocate_one<Sample>() {
                None => {
                    let from_failure = loan_read(ledger_domain) { |stable|
                        read(ref_from_ptr(read, ledger_alias, stable))
                    };
                    assert(from_failure@count == usize(11));
                    assert(from_failure@signature == u16(313));
                    let ledger_ended = loan_exclusive_read(ledger_domain) { |ending|
                        destroy(ledger_alias, ending)
                    };
                    let ledger_raw = erase_slot<Ledger>(ledger_ended);
                    finalize_domain(ledger_domain);
                    deallocate(ledger_owner, ledger_raw);
                    unit
                },
                Some(sample_grant) => {
                    let OneBacking { allocation, raw } = sample_grant;
                    let sample_owner = allocation;
                    let sample_slot = into_slot<Sample>(raw);
                    let sample_domain = lifetime_domain();
                    let ptr = loan_read(sample_domain) { |stable|
                        initialize(sample_slot, Sample { sample: u16(13), sequence: u8(6) }, stable)
                    };
                    let prior_sample = loan_read(sample_domain) { |stable|
                        let ref = ref_from_ptr(write, ptr, stable);
                        replace(ref, Sample { sample: u16(101), sequence: u8(6) })
                    };
                    let current_sample = loan_read(sample_domain) { |stable|
                        read(ref_from_ptr(read, ptr, stable))
                    };
                    assert(prior_sample@sample == u16(13));
                    assert(current_sample@sample == u16(101));
                    assert(current_sample@sequence == u8(6));
                    let sample_ended = loan_exclusive_read(sample_domain) { |ending|
                        destroy(ptr, ending)
                    };
                    let sample_raw = erase_slot<Sample>(sample_ended);
                    finalize_domain(sample_domain);
                    deallocate(sample_owner, sample_raw);
                    unit
                },
            };
            let before = loan_read(ledger_domain) { |stable|
                let ref = ref_from_ptr(write, ledger_alias, stable);
                replace(ref, Ledger { count: usize(27), signature: u16(313), flags: u8(29) })
            };
            assert(before@count == usize(11));
            let current_ledger = loan_read(ledger_domain) { |stable|
                read(ref_from_ptr(read, ledger_alias, stable))
            };
            assert(current_ledger@count == usize(27));
            assert(current_ledger@signature == u16(313));
            assert(current_ledger@flags == u8(29));
            let ledger_ended = loan_exclusive_read(ledger_domain) { |ending|
                destroy(ledger_alias, ending)
            };
            let ledger_raw = erase_slot<Ledger>(ledger_ended);
            finalize_domain(ledger_domain);
            deallocate(ledger_owner, ledger_raw);
            unit
        },
    }
}
