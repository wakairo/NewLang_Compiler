fn copy(item: Later) -> Later { item }
struct Later { first: Earlier, count: usize }
struct Earlier { marker: u8 }
