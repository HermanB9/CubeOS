"""Offline release audit. Never opens serial ports or runs packaged programs."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import zipfile

root = Path(__file__).resolve().parents[1]
release = root/"release"
checks = (release/"SHA256SUMS.txt").read_text("ascii").splitlines()
expected = {f"CubeOS-{item}-v2.5.0.zip" for item in ("Studio","Firmware","Linux")}
expected.add("CubeOS-Preview-v2.5.0.exe")
assert len(checks) == 4 and {line[66:] for line in checks} == expected
blocked = {".private",".git",".cache","backups",".venv","managed_components","__pycache__","config.json",
           "job.json","cloud.json","link.json","gpu1.json","gpu2.json","gpu3.json","pc.json",".env"}


def inspect(name, data):
    p = PurePosixPath(name)
    assert not p.is_absolute() and ".." not in p.parts and not blocked.intersection(p.parts), name
    assert "\\" not in name and ":" not in name
    assert not re.search(rb"(?i)[a-z]:[\\/](users|anaconda|espressif|cubeos)[\\/]", data), name
    # TLS libraries store adjacent, NUL-separated parser labels in the ROM image.
    # Accept only that exact empty pair. Flag unmatched headers and actual payloads.
    for marker in re.finditer(rb"-----BEGIN ((?:RSA |OPENSSH |EC |ENCRYPTED )?PRIVATE KEY)-----", data):
        prefix = b"-----END " + marker[1] + b"-----\0"
        before = data[:marker.start()]
        assert name.endswith(".bin") and before.endswith(prefix) and data[marker.end()] == 0, name
    if p.suffix == ".py":
        compile(data, name, "exec")


for line in checks:
    digest, name = line.split("  ")
    path = release/name
    assert hashlib.sha256(path.read_bytes()).hexdigest() == digest, name
    if path.suffix == ".exe":
        inspect(name, path.read_bytes())
        continue
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        names = set(z.namelist())
        assert len(names) == len(z.namelist())
        assert {"LICENSE","NOTICE","README.md","THIRD_PARTY.md"} <= names
        for entry in names:
            inspect(entry, z.read(entry))
        if "Firmware" in name:
            assert {"tools/flash_cube.py","Flash-CubeOS.cmd","requirements-flash.txt"} <= names
            m = json.loads(z.read("images/manifest.json"))
            assert m["version"] == "2.5.0" and len(m["images"]) == 6
            for item in m["images"]:
                data = z.read("images/"+item["file"])
                assert len(data) == item["bytes"] and hashlib.sha256(data).hexdigest() == item["sha256"]
        elif "Studio" in name:
            assert {"tools/cube_link.py","tools/cube_pc.py","tools/cube_cloud.py","tools/cube_job.py",
                    "tools/linux_probe.py","tools/studio.html","examples/train_fc.py","CubeOS-Link.cmd"} <= names
        else:
            assert {"cube_cloud.py","cube_server.py","linux_probe.py","cube_job.py"} <= names
print("PASS release checksums, ZIP contents, image hashes, companion scripts and privacy checks")
