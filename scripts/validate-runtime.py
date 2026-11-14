"""Local Windows release-candidate measurement; no traffic is generated or uploaded."""
from pathlib import Path
import json
import os
import platform
import subprocess
import time
import psutil

root = Path(__file__).resolve().parents[1]
output = root / "build" / "validation"
output.mkdir(parents=True, exist_ok=True)
executable = root / "dist" / "NetMeter" / "bin" / "netmeter.exe"
environment = dict(os.environ)
# Verify deployment independence from development Qt / MinGW / Python search paths.
environment["PATH"] = os.pathsep.join(
    p for p in environment.get("PATH", "").split(os.pathsep)
    if ".tools" not in p.lower() and "\\qt\\" not in p.lower()
)
environment.pop("QT_PLUGIN_PATH", None)
environment.pop("QT_QPA_PLATFORM_PLUGIN_PATH", None)
environment.pop("CMAKE_PREFIX_PATH", None)
started = time.monotonic()
child = subprocess.Popen([
    str(executable), "--data-dir", str(output / "profile"),
    "--screenshot", str(output / "meter-real.png"), "--capture-delay", "40000"
], env=environment)
process = psutil.Process(child.pid)
time.sleep(5)
cpu_start = sum(process.cpu_times()[:2])
measurement_start = time.monotonic()
working_sets = []
for _ in range(6):
    time.sleep(5)
    working_sets.append(process.memory_info().rss)
elapsed = time.monotonic() - measurement_start
cpu_seconds = sum(process.cpu_times()[:2]) - cpu_start
exit_code = child.wait(timeout=15)
report = {
    "platform": platform.platform(),
    "logical_processors": psutil.cpu_count(),
    "physical_memory_GiB": round(psutil.virtual_memory().total / 2**30, 2),
    "build": "Release; Qt 6.8.3; MinGW GCC 13.1; Windows x64",
    "sample_interval_ms": 1000,
    "warmup_seconds": 5,
    "measurement_seconds": elapsed,
    "process_cpu_seconds": cpu_seconds,
    "cpu_percent_one_logical_processor": 100 * cpu_seconds / elapsed,
    "cpu_percent_machine": 100 * cpu_seconds / elapsed / psutil.cpu_count(),
    "working_set_MiB_min": min(working_sets) / 2**20,
    "working_set_MiB_max": max(working_sets) / 2**20,
    "working_set_MiB_samples": [round(x / 2**20, 2) for x in working_sets],
    "runtime_seconds": time.monotonic() - started,
    "exit_code": exit_code,
    "capture_exists": (output / "meter-real.png").is_file(),
    "development_qt_removed_from_path": True,
    "limitations": "Short desktop run; no generated traffic. Not an extended-runtime, VPN, or suspend hardware test."
}
(output / "performance.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
print(json.dumps(report, indent=2))
if exit_code != 0 or not report["capture_exists"]:
    raise SystemExit(1)
