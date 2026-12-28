fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = m, c_2 = len(s)) {
        if (i_1 >= len(s)) { return i_1; } else { unit };
        let r_3 = loop (i_4 = usize(0), c_5 = c_2) {
            if (i_4 >= m) { break c_2; } else { unit };
            if (i_1 >= len(s)) { return i_4; } else { unit };
            let t_6 = c_2;
            let r_7 = loop (i_8 = c_2, c_9 = i_1) {
                if (i_8 >= m) { break c_9; } else { unit };
                let t_10 = i_1 * usize(1);
                if (c_9 < len(s)) { store(element(s, c_9), u8(7)); } else { unit };
                continue(i_8 + usize(1), i_8);
            };
            if (i_1 >= r_7) { break c_5; } else { unit };
            continue(i_4 + usize(1), c_5 + usize(1));
        };
        continue(i_1 + usize(1), c_2 / usize(2));
    }
}
