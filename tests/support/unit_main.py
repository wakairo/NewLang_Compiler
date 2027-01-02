"""A program starts at a `main` of `unit`. What gave a number is its own function."""

from pathlib import Path


def started(source, directory):
    """The same source, or a copy in which `main` only calls what gave a number."""
    source = Path(source)
    text = source.read_text()
    if "fn main() -> usize" not in text:
        return source
    copy = Path(directory) / source.name
    copy.write_text(text.replace("fn main() -> usize", "fn answer() -> usize", 1)
                    + "\nfn main() -> unit {\n    answer();\n    unit\n}\n")
    return copy
