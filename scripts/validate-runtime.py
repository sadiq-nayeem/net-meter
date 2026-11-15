"""Local Windows release-candidate measurement; no traffic is generated or uploaded."""
from pathlib import Path
import argparse
from datetime import datetime, timezone
import hashlib
import json
import math
import os
import platform
import subprocess
import time
import psutil

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--executable", required=True, type=Path)
parser.add_argument("--output", type=Path)
parser.add_argument("--warmup", type=float, default=5)
parser.add_argument("--duration", type=float, default=30)
parser.add_argument("--sample-period", type=float, default=5)
args = parser.parse_args()
if os.name != "nt":
    parser.error("This harness measures native Windows working set, not Linux desktop behavior.")
for name in ("warmup", "duration", "sample_period"):
    if not math.isfinite(getattr(args, name)) or getattr(args, name) <= 0:
        parser.error(f"{name.replace('_', '-')} must be positive and finite")
if args.warmup + args.duration + 5 > 120:
    parser.error("warmup + duration + 5 must fit the app's 120-second capture limit")
run_id = datetime.now(timezone.utc).strftime("runtime-%Y%m%dT%H%M%S%fZ")
output = (args.output or root / "build" / "validation" / run_id).resolve()
output.mkdir(parents=True, exist_ok=True)
executable = args.executable.resolve(strict=True)
environment = dict(os.environ)
# Verify deployment independence from development Qt / MinGW / Python search paths.
system_root = Path(os.environ["SystemRoot"])
environment["PATH"] = os.pathsep.join(map(str, (executable.parent, system_root / "System32", system_root)))
for key in ("QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "CMAKE_PREFIX_PATH", "QT_QPA_PLATFORM", "QT_LOGGING_RULES"):
    environment.pop(key, None)
environment["QT_FORCE_STDERR_LOGGING"] = "1"
capture = output / (run_id + ".png")
started = time.monotonic()
child = subprocess.Popen([
    str(executable), "--data-dir", str(output / run_id / "profile"),
    "--screenshot", str(capture), "--capture-delay", str(math.ceil((args.warmup + args.duration + 5) * 1000))
], env=environment)
try:
    process = psutil.Process(child.pid)
    time.sleep(args.warmup)
    cpu_start = sum(process.cpu_times()[:2])
    measurement_start = time.monotonic()
    working_sets = []
    private_commit = []
    while time.monotonic() - measurement_start < args.duration:
        remaining = max(0, args.duration - (time.monotonic() - measurement_start))
        time.sleep(min(args.sample_period, remaining))
        memory = process.memory_info()
        working_sets.append(memory.rss)
        private_commit.append(memory.private)
    elapsed = time.monotonic() - measurement_start
    cpu_seconds = sum(process.cpu_times()[:2]) - cpu_start
    exit_code = child.wait(timeout=15)
    report = {
        "platform": platform.platform(),
        "logical_processors": psutil.cpu_count(),
        "physical_memory_GiB": round(psutil.virtual_memory().total / 2**30, 2),
        "executable": str(executable),
        "executable_sha256": hashlib.sha256(executable.read_bytes()).hexdigest(),
        "statistics_window": "Not opened during the measurement; default meter workflow",
        "sample_interval_ms": 1000,
        "warmup_seconds": args.warmup,
        "measurement_seconds": elapsed,
        "process_cpu_seconds": cpu_seconds,
        "cpu_measurement_note": "No CPU-time increment was reported in this interval; this does not establish zero CPU use."
            if cpu_seconds == 0 else "Process CPU time measured over the elapsed monotonic interval.",
        "cpu_percent_one_logical_processor": 100 * cpu_seconds / elapsed,
        "cpu_percent_machine": 100 * cpu_seconds / elapsed / psutil.cpu_count(),
        "working_set_MiB_min": min(working_sets) / 2**20,
        "working_set_MiB_max": max(working_sets) / 2**20,
        "working_set_MiB_samples": [round(x / 2**20, 2) for x in working_sets],
        "private_commit_MiB_samples": [round(x / 2**20, 2) for x in private_commit],
        "runtime_seconds": time.monotonic() - started,
        "exit_code": exit_code,
        "capture_exists": capture.is_file(),
        "development_qt_removed_from_path": True,
        "limitations": "Short desktop run; no generated traffic. Not an extended-runtime, VPN, or suspend hardware test."
    }
    (output / "performance.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))
    if exit_code != 0 or not report["capture_exists"]:
        raise SystemExit(1)
finally:
    # Stop only the isolated validation child created by this invocation.
    if child.poll() is None:
        child.kill()
        child.wait(timeout=5)
