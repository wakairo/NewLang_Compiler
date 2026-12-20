struct SetupRequest { channel: u8, route: u8, qos: u8, enabled: bool }
struct Snapshot { channel: u8, route: u8, qos: u8 }
struct ChannelDraft { channel: u8 }
struct RouteDraft { route: u8, qos: u8 }
struct AppliedConfig { status: u8, current: Snapshot }

sum StageOutcome { Prepared(Snapshot), NoChannel, NoRoute, Withdrawn }

fn inspect_drafts(ch: ChannelDraft, rt: RouteDraft) -> StageOutcome {
    StageOutcome::Prepared(Snapshot {
        channel: ch@channel,
        route: rt@route,
        qos: rt@qos,
    })
}

fn stage_config(request: SetupRequest) -> StageOutcome {
    match try_allocate_one<ChannelDraft>() {
        None => { StageOutcome::NoChannel },
        Some(first_grant) => {
            let OneBacking { allocation, raw } = first_grant;
            let first_allocation = allocation;
            let first_slot = into_slot<ChannelDraft>(raw);
            let first_life = lifetime_domain();
            let first_ptr = loan_read(first_life) { |stable|
                initialize(first_slot, ChannelDraft { channel: request@channel }, stable)
            };

            let outcome = match try_allocate_one<RouteDraft>() {
                None => { StageOutcome::NoRoute },
                Some(second_grant) => {
                    let OneBacking { allocation, raw } = second_grant;
                    let second_slot = into_slot<RouteDraft>(raw);
                    let second_life = lifetime_domain();
                    let second_ptr = loan_read(second_life) { |stable|
                        initialize(second_slot, RouteDraft {
                            route: request@route,
                            qos: request@qos,
                        }, stable)
                    };
                    let prepared = if (request@enabled) {
                        let ch = loan_read(first_life) { |stable|
                            let current = ref_from_ptr(read, first_ptr, stable);
                            read(current)
                        };
                        let rt = loan_read(second_life) { |stable|
                            let current = ref_from_ptr(read, second_ptr, stable);
                            read(current)
                        };
                        inspect_drafts(ch, rt)
                    } else {
                        StageOutcome::Withdrawn
                    };
                    let second_empty = loan_exclusive_read(second_life) { |ending|
                        destroy(second_ptr, ending)
                    };
                    let second_raw = erase_slot<RouteDraft>(second_empty);
                    finalize_domain(second_life);
                    deallocate(allocation, second_raw);
                    prepared
                },
            };

            let first_empty = loan_exclusive_read(first_life) { |ending|
                destroy(first_ptr, ending)
            };
            let first_raw = erase_slot<ChannelDraft>(first_empty);
            finalize_domain(first_life);
            deallocate(first_allocation, first_raw);
            outcome
        },
    }
}

fn apply_config(request: SetupRequest, previous: Snapshot) -> AppliedConfig {
    match stage_config(request) {
        Prepared(candidate) => { AppliedConfig { status: u8(0), current: candidate } },
        NoChannel => { AppliedConfig { status: u8(1), current: previous } },
        NoRoute => { AppliedConfig { status: u8(2), current: previous } },
        Withdrawn => { AppliedConfig { status: u8(3), current: previous } },
    }
}

fn verify(request: SetupRequest, expected_status: u8, expected: Snapshot) -> unit {
    let previous = Snapshot { channel: u8(3), route: u8(8), qos: u8(1) };
    let observed = apply_config(request, previous);
    let current = observed@current;
    assert(observed@status == expected_status);
    assert(current@channel == expected@channel);
    assert(current@route == expected@route);
    assert(current@qos == expected@qos);
    assert(previous@channel == u8(3));
    assert(previous@route == u8(8));
    assert(previous@qos == u8(1));
}

fn main() -> unit {
    let request = SetupRequest { channel: u8(46), route: u8(31), qos: u8(2), enabled: true };
    let previous = Snapshot { channel: u8(3), route: u8(8), qos: u8(1) };
    let updated = Snapshot { channel: u8(46), route: u8(31), qos: u8(2) };
    verify(request, u8(1), previous);
    verify(request, u8(2), previous);
    verify(request, u8(0), updated);
    let disabled = SetupRequest { channel: u8(46), route: u8(31), qos: u8(2), enabled: false };
    verify(disabled, u8(3), previous);
}
