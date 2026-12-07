struct Message { code: u8 }
fn tag(value: Message, source: ref<read,u8>) -> u8 {
    value@code
}
