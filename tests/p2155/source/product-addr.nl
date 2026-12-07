struct Message { code: u8 }
fn tag(source: addr, value: Message) -> u8 {
    value@code
}
