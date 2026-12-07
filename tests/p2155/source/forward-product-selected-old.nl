fn echo(settings: Settings) -> Settings {
    settings
}
struct Bounds { width: usize }
fn adjust(settings: Settings, limits: Bounds, next: usize, enabled: bool) -> Settings {
    let old = loan_write(settings@count) { |w| replace(w, next) };
    let Rate { active } = settings@policy;
    let retained = limits@width;
    let chosen = if (active) { old } else { retained };
    Settings { policy: Rate { active: enabled }, count: chosen, octet: settings@octet }
}
struct Settings { count: usize, policy: Rate, octet: u8 }
struct Rate { active: bool }
fn main() -> unit {
    let enabled = usize(2) < usize(3);
    let input = Settings { octet: u8(77), count: usize(4098), policy: Rate { active: enabled } };
    let forwarded = adjust(echo(input), Bounds { width: usize(9254) }, usize(6501), enabled);
    let Settings { policy, octet, count } = forwarded;
    let Rate { active } = policy;
    let original = input@count;
    unit
}
