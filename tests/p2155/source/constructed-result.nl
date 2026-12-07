struct Token { code: u8, tag: u8 }

fn octet(input: u8) -> u8 {
    let copy = input;
    copy
}

fn make(code: u8, tag: u8) -> Token {
    Token{tag: octet(tag), code: octet(code)}
}

fn select(first: Token, second: Token) -> u8 {
    let Token{code, tag} = first;
    let other = second@code;
    other
}

fn main() -> unit {
    let former = Token{code: u8(23), tag: u8(199)};
    let latter = make(u8(173), u8(61));
    let selected = select(make(u8(89), u8(149)), latter);
    let saved = former@code;
    let sign = latter@tag;
    let copied = selected;
    unit
}
