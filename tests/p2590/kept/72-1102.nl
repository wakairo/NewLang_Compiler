fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0), c_2 = m) {
        if (i_1 == len(s)) { return i_1; } else { unit };
        store(element(s, i_1), read(element(s, i_1)));
        let r_3 = loop (i_4 = m, c_5 = usize(2)) {
            if (i_4 >= c_2) { break usize(1); } else { unit };
            store(element(s, c_5), read(element(s, c_5)));
            continue(i_4 + usize(1), n);
        };
        continue(i_1 + usize(1), c_2 / usize(2));
    }
}
