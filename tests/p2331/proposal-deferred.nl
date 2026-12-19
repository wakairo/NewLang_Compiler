// PRODUCT-MEMBER-TYPE（K は Copy かつ storable。実際の理由は §16.4 の Deferred）
sum K { A, B(u8) }
struct H { k: K, n: u8 }
