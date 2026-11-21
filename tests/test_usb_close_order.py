"""Exercise the receiver's USB teardown against a recording USB backend."""
import argparse
import json
import os
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
args = parser.parse_args()
port = root / "src"
out = root / "build" / "close_order"
out.mkdir(parents=True, exist_ok=True)
backend = (port / "native/src/usb_qnx.c").read_text()
start = backend.index("void cp_usb_close(")
end = backend.index("static int match_interface(", start)
(out / "usb-close.inc").write_text(backend[start:end], encoding="ascii")
exe = out / "usb-close-test.exe"
subprocess.run([args.cc, "-Werror",
                "-I" + str(out), str(root / "tests/fixtures/usb_close_order.c"), "-o", str(exe)], check=True)
# Each character identifies a recorded call. The mock never frees real USB memory.
expected = {
    "full": "acacacubdxlh", "urb_only": "udxlh", "buffer_only": "bdxlh",
    "no_device": "xlh", "no_connection": "lh", "pipe_error": "acacacdx",
    "abort_error": "acacacdx", "detach_error": "acacacubdx",
    "disconnect_error": "acacacubdx", "null": "",
}
traces = {}
if "u->bulk_wait.pending" in backend[start:end]:
    expected["callback_pending"] = "acacac"
for name, calls in expected.items():
    result = subprocess.run([str(exe), name], capture_output=True, text=True, timeout=5, check=True)
    trace = result.stdout.split("calls=")[-1].strip()
    if trace != calls:
        raise SystemExit(f"{name}: expected {calls}, observed {trace}")
    traces[name] = trace
(out / "report.json").write_text(json.dumps({"source": "src", "traces": traces,
                                             "backend": "recording mock"}, indent=2))
print(f"Passed {len(traces)} USB teardown cases")
