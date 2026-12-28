fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = m) {
        if (i_1 >= len(s)) { return i_1; } else { unit };
        let r_3 = loop (i_4 = usize(0), c_5 = i_1) {
            if (i_4 == n) { break m; } else { unit };
            if (m <= usize(0)) { return len(s); } else { unit };
            continue(i_4 + usize(1), if (n <= usize(0)) { c_5 } else { c_5 });
        };
        if (r_3 >= usize(0)) { return usize(2); } else { unit };
        continue(i_1 + usize(1));
    }
}
