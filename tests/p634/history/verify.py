"""Replay the original P634/P605 identity checks with fixed Git objects."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def replay(repo, history, work, env):
    def git(*args, data=None):
        return subprocess.run(
            ["git", "-C", work, *args], input=data, stdout=subprocess.PIPE,
            check=True, env=env,
        ).stdout

    manifest = json.loads((history / "manifest.json").read_bytes())
    for path, expected in manifest["inputs_from_preimage_commit"].items():
        data = (repo / path).read_bytes()
        assert sha256(data) == expected, path
        target = work / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)

    # The archived wrapper copies both test directories in either mode.
    # Its P634 mode never imports the current P603 native helper.
    (work / "tests/p603").mkdir()

    # The pack contains the old commit, the required trees and proof blobs.
    # Reuse the original arithmetic blob already vendored by P1492.
    pack = (history / "p605.gitpack").read_bytes()
    assert sha256(pack) == manifest["pack_sha256"], "P605 historical pack"
    git("init", "--quiet", "--object-format=sha1", "--template=")
    git("index-pack", "--stdin", data=pack)
    arithmetic = work / "tests/p1492/history/usize_addition-p605.c"
    blob = git("hash-object", "-w", "--stdin", data=arithmetic.read_bytes())
    assert blob.decode().strip() == manifest["proof_blobs"]["src/usize_addition.c"]

    frozen = json.loads((work / "tests/p605/frozen.json").read_bytes())
    proof = manifest["proof_commit"]
    assert proof == frozen["fixed_main"]
    assert git("rev-parse", f"{proof}^{{tree}}").decode().strip() == manifest["proof_tree"]
    assert set(manifest["proof_blobs"]) == set(frozen["adopted_proof_files"])
    for path, expected in frozen["adopted_proof_files"].items():
        revision = f"{proof}:{path}"
        blob = git("rev-parse", revision).decode().strip()
        data = git("cat-file", "blob", revision)
        assert blob == manifest["proof_blobs"][path] and sha256(data) == expected, path
        target = work / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        print(f"P605 historical readback {path} Git {blob} SHA-256 {expected}")

    # Replay the later fixed preimage through the original projection and
    # mutation checks. The legacy runner's HEAD is local to this fixture.
    preimage = git("cat-file", "blob", manifest["preimage_blob"])
    assert sha256(preimage) == manifest["preimage_sha256"]
    (work / "src/semantic_internal.h").write_bytes(preimage)
    git("update-ref", "--no-deref", "HEAD", proof)
    assert git("rev-parse", "HEAD").decode().strip() == proof
    print(f"P634 projection preimage Git {manifest['preimage_blob']}", flush=True)
    print("Legacy readback labels refer to the fixed fixture. "
          "Current CLI and native checks run in p605_arithmetic_comparison.integration.",
          flush=True)
    subprocess.run(
        [sys.executable, "-B", work / "tests/p1098/historical_forward.py", "p634", work],
        cwd=work, check=True, env=env,
    )


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Historical replay requires Python assertions")
    history = Path(__file__).resolve().parent
    # Keep the fixture Git store independent even when CTest is run from a
    # Git environment with an explicitly selected worktree or object store.
    env = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    with tempfile.TemporaryDirectory(prefix="p634-fixed-") as directory:
        replay(history.parents[2], history, Path(directory), env)
