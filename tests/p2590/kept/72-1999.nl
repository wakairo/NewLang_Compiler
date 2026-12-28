fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = n, c_2 = usize(0)) {
        if (i_1 == n) { return usize(2); } else { unit };
        if (n < m) { return len(s); } else { unit };
        let r_3 = loop (i_4 = usize(0), c_5 = usize(0)) {
            if (i_4 == len(s)) { break i_4; } else { unit };
            if (i_1 != m) { return c_2; } else { unit };
            continue(i_4 + usize(1), if (c_2 <= i_4) { c_2 } else { c_5 });
        };
        continue(i_1 + n, c_2 + usize(1));
    }
}
