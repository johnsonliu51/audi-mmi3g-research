"""Compile and run the QNX bulk path against simulated USB completions."""
import argparse
import json
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
args = parser.parse_args()
port = root / "src"
out = root / "build" / "bulk_io"
out.mkdir(parents=True, exist_ok=True)
src = (port / "native/src/usb_qnx.c").read_text()
(out / "usb-r6-io.inc").write_text(src[src.index("static uint64_t monotonic_ms("):], encoding="ascii")
ncm = (port / "receiver.c").read_text()
ncm_sections = [("static void bulk_received(", "static void close_bulk("),
                ("static int bulk_write(", "struct live_net {"),
                ("static int poll_bulk(", "static int network_smoke(")]
(out / "ncm-r6-io.inc").write_text("\n".join(ncm[ncm.index(start):ncm.index(end, ncm.index(start))]
                                               for start, end in ncm_sections), encoding="ascii")
exe = out / "bulk-io.exe"
subprocess.run([args.cc, "-std=gnu99", "-Wall", "-Werror", "-pthread",
                "-I" + str(out), "-I" + str(port), str(root / "tests/fixtures/qnx_bulk_io.c"),
                "-o", str(exe)], check=True)
cases = "success delayed zlp short_out short_in setup_error submit_error driver_timeout stall overrun late".split()
cases += "ncm_out ncm_out_timeout ncm_rx ncm_rx_timeout ncm_rx_stall ncm_rx_submit ncm_frame_error".split()
traces = {}
for case in cases:
    proc = subprocess.run([str(exe), case], check=True, timeout=8, capture_output=True, text=True)
    traces[case] = (proc.stderr + proc.stdout).splitlines()
(out / "report.json").write_text(json.dumps({"backend": "simulated USB; real host semaphore",
                                            "cases": traces}, indent=2))
print(f"Passed {len(cases)} bulk I/O cases")
