struct Report { part: Payload, marker: u8 }
struct Payload { content: Counter, valid: u8 }
struct Counter { count: usize }
fn edit(item: Report, replacement: Payload) -> Report {
    let prior = loan_write(item@part) { |w| replace(w, replacement) };
    let retired = prior@content;
    let old = retired@count;
    let current = item@part;
    let data = current@content;
    let new = data@count;
    Report { marker: item@marker, part: current }
}
fn main() -> unit {
    let original = Report {
        marker: u8(23),
        part: Payload { valid: u8(1), content: Counter { count: usize(4019) } }
    };
    let result = edit(original, Payload { valid: u8(0), content: Counter { count: usize(7311) } });
    let Report { part, marker } = result;
    let Payload { content, valid } = part;
    let latest = content@count;
    let original_part = original@part;
    let original_content = original_part@content;
    let initial = original_content@count;
    unit
}
