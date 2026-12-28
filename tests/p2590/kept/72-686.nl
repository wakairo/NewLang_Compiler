fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0), c_2 = usize(0)) {
        if (i_1 == n) { return usize(0); } else { unit };
        let r_3 = loop (i_4 = usize(0)) {
            if (i_4 == c_2) { break c_2; } else { unit };
            store(element(s, i_4), u8(7));
            let r_6 = loop (i_7 = i_1, c_8 = i_4) {
                if (i_7 == i_4) { break usize(2); } else { unit };
                continue(i_7 + usize(1), c_8);
            };
            if (r_6 <= i_4) { break usize(2); } else { unit };
            continue(i_4 + usize(2));
        };
        continue(i_1 + usize(1), c_2 / usize(2));
    }
}
