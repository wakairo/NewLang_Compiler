fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0)) {
        if (i_1 >= m) { return n; } else { unit };
        if (m >= n) { return n; } else { unit };
        let r_3 = loop (i_4 = usize(0), c_5 = n) {
            if (i_4 >= len(s)) { break i_1; } else { unit };
            let r_6 = loop (i_7 = i_4) {
                if (i_7 == n) { break c_5; } else { unit };
                continue(i_7 + usize(1));
            };
            if (r_6 != usize(0)) { break m; } else { unit };
            continue(i_4 + usize(1), i_4);
        };
        continue(i_1 + usize(1));
    }
}
