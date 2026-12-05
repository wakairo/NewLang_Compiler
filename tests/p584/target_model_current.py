"""Keep P584's target checks and use the adjacent unsupported call shape."""
import hashlib
from pathlib import Path


original = Path(__file__).with_name("target_model_test.py")
raw = original.read_bytes()
if hashlib.sha256(raw).hexdigest() != "fc620eb66a97ae728c2c515960dbd3fde6da51a0e8a13dc8cf2d97e182c7f80f":
    raise SystemExit("Frozen P584 target test changed")

# P2137 runs the frozen two-argument discard as a positive. The same refusal
# check now uses the adjacent callee with a conditional body.
before = "('backend_unsupported', 'V1-BACKEND-UNSUPPORTED', 4),"
after = "('conditional_call_unsupported', 'V1-BACKEND-UNSUPPORTED', 4),"
text = raw.decode()
if text.count(before) != 1:
    raise SystemExit("Expected one historical backend refusal")
exec(compile(text.replace(before, after, 1), str(original), "exec"),
     {"__file__": str(original), "__name__": "__main__"})
