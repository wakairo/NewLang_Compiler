struct Letter { seal: u8 }
struct Box { root: ptr<Letter>, room: Allocation }
fn f(px60: ptr<Letter>, px61: ptr<Letter>, mx62: Allocation, mx63: Allocation, c: bool, d: bool, u1: LifetimeDomain, u2: LifetimeDomain) -> u8 { let ax19 = Box { root: px60, room: mx62 }; let ax20 = Box { root: px61, room: mx63 }; let Box { root: px21, room: mx22 } = ax19;
    let ox23 = Box { root: px21, room: mx22 };
    let ox24 = match try_allocate_one<Letter>() { None => { ox23 }, Some(gx25) => { let OneBacking { allocation: mx26, raw: wx27 } = gx25; let ix28 = into_slot<Letter>(wx27); let qx29 = loan_read(u1) { |s| initialize(ix28, Letter { seal: u8(2) }, s) };
    let ox30 = Box { root: qx29, room: mx26 }; let Box { root: px31, room: mx32 } = ox23;  let ex34 = loan_exclusive_read(u1) { |w| destroy(px31, w) }; deallocate(mx32, erase_slot<Letter>(ex34)); ox30 }, };
    let ox50 = loop (lx35 = ox24, lx36 = ax20, ix38 = u8(0)) { if (ix38 >= u8(2)) { let Box { root: px39, room: mx40 } = lx35;  let ex42 = loan_exclusive_read(u1) { |w| destroy(px39, w) }; deallocate(mx40, erase_slot<Letter>(ex42)); break lx36; } else { unit };
    let ox46 = { let Box { root: px47, room: mx48 } = lx35;  let ox49 = Box { root: px47, room: mx48 }; ox49 }; continue(ox46, lx36, ix38 + u8(1)); }; let Box { root: px51, room: mx52 } = ox50; let ex53 = loan_exclusive_read(u1) { |w| destroy(px51, w) }; let qx54 = loan_read(u1) { |s| initialize(ex53, Letter { seal: u8(2) }, s) };
    let ox55 = Box { root: qx54, room: mx52 }; let Box { root: px56, room: mx57 } = ox55;  let ex59 = loan_exclusive_read(u1) { |w| destroy(px56, w) }; deallocate(mx57, erase_slot<Letter>(ex59)); finalize_domain(u1); finalize_domain(u2); u8(1) }

fn main() -> unit { unit }
