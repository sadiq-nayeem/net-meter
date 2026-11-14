"""Fetch only explicitly pinned official packaging tools; abort on any mismatch."""
from pathlib import Path
import hashlib
import json
import shlex
import urllib.request

root = Path(__file__).resolve().parents[2]
destination = root / "build" / "appimage-tools"
destination.mkdir(parents=True, exist_ok=True)
tools = json.loads((root / "packaging/linux/tools.json").read_text(encoding="utf-8"))
for tool in tools:
    filename = tool["filename"]
    if Path(filename).name != filename:
        raise SystemExit("Invalid packaging-tool filename")
    request = urllib.request.Request(tool["url"], headers={"User-Agent": "NetMeter-packaging"})
    with urllib.request.urlopen(request, timeout=120) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != tool["sha256"]:
        raise SystemExit(f"Checksum mismatch for {filename}; review official release metadata before updating tools.json")
    path = destination / filename
    path.write_bytes(data)
    path.chmod(0o755)
    print(f"Verified {filename}")
variables = {"LINUXDEPLOY": destination / "linuxdeploy", "APPIMAGETOOL": destination / "appimagetool",
             "APPIMAGE_RUNTIME": destination / "runtime-x86_64"}
lines = [f"export {key}={shlex.quote(str(value))}" for key, value in variables.items()]
lines.append(f"export PATH={shlex.quote(str(destination))}:\"$PATH\"")
(destination / "env.sh").write_text("\n".join(lines) + "\n", encoding="utf-8")
