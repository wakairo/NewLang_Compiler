struct Message { code: u8 }
fn load(source: ptr<u8>) -> Message {
    Message { code: u8(47) }
}
