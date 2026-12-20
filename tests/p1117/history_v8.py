"""Verify P1117 freeze-v8 originals from the repository root.

Run python3 tests/p1117/history_v8.py [p1117-directory]. The optional directory
lets the same command check a restored copy or detect changes in a test copy.
Original Git commit aa7d3bb9887775adf7b590badafae577bc84209d,
tree 2e79a238ef8ea5ddb7045697f988c726ae9af39a, under tests/p1117.
"""
import argparse
import hashlib
from io import BytesIO
import json
from pathlib import Path
import zipfile


MANIFEST_SHA256 = "69441c3c20fd5ed3cd8ec2d973813d9b071581ee0b1355df56c721f50e8ca29a"
ARCHIVE = "evidence/inputs-v8.zip"


def check_hash(content, expected, name):
    if hashlib.sha256(content).hexdigest() != expected:
        raise ValueError(f"SHA-256 mismatch: {name}")


def verify(data):
    manifest_bytes = (data / "freeze-v8.json").read_bytes()
    check_hash(manifest_bytes, MANIFEST_SHA256, "freeze-v8.json")
    manifest = json.loads(manifest_bytes)
    files = manifest["files"]
    if files["freeze-v7.json"] != manifest["previous_manifest_sha256"]:
        raise ValueError("parent manifest SHA-256 mismatch: freeze-v7.json")
    for name, expected in files.items():
        check_hash((data / name).read_bytes(), expected, name)

    archive_bytes = (data / ARCHIVE).read_bytes()
    check_hash(archive_bytes, manifest["archive_sha256"], ARCHIVE)
    with zipfile.ZipFile(BytesIO(archive_bytes)) as archive:
        if sorted(archive.namelist()) != sorted(files):
            raise ValueError(f"member list mismatch: {ARCHIVE}")
        for name, expected in files.items():
            check_hash(archive.read(name), expected, f"{ARCHIVE}:{name}")
    return len(files)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("directory", nargs="?", type=Path,
                        default=Path(__file__).resolve().parent)
    data = parser.parse_args().directory
    try:
        count = verify(data)
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        raise SystemExit(f"P1117 freeze-v8: {error}") from error
    print(f"P1117 freeze-v8: verified {count} Git paths and {count} ZIP members")


if __name__ == "__main__":
    main()
