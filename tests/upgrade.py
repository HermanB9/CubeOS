"""Exercise the actual distributed installer with mocked hardware only."""
from importlib.util import spec_from_file_location, module_from_spec
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import MagicMock, patch
from zipfile import ZipFile
import sys

root = Path(__file__).resolve().parents[1]
cache = root / ".cache"
cache.mkdir(exist_ok=True)


def rejects(fn, *args):
    try:
        fn(*args)
    except RuntimeError:
        return
    raise AssertionError("Unsafe input accepted")


with TemporaryDirectory(dir=cache) as temp:
    with ZipFile(root/"release/CubeOS-Firmware-v2.5.0.zip") as z:
        z.extractall(temp)
    spec = spec_from_file_location("installer", Path(temp)/"tools/flash_cube.py")
    f = module_from_spec(spec)
    spec.loader.exec_module(f)
    with patch.object(f, "comports", side_effect=AssertionError), patch.object(sys, "argv", ["installer","--check"]):
        f.main()
    images = f.load_images()
    assert len(images) == 6
    ports = [SimpleNamespace(vid=0x303a, pid=0x1001, device="COM8")]
    with patch.object(f, "comports", return_value=ports):
        assert f.select_port() == "COM8"
        ports.append(SimpleNamespace(vid=0x303a, pid=0x1001, device="COM9"))
        rejects(f.select_port)
        assert f.select_port("com9") == "COM9"
        rejects(f.select_port, "COM1")
    data = bytearray(b"\xff"*f.SIZE)
    rejects(f.select_images, data, images)
    for offset, blob in images:
        data[offset:offset+len(blob)] = blob
    assert f.select_images(data, images) == []
    data[f.APP] ^= 1
    assert f.select_images(data, images) == [(f.APP, dict(images)[f.APP])]
    data[0xa00000] ^= 1
    assert len(f.select_images(data, images)) == 2
    with patch.object(f, "CLOUD_LENGTH", 8), patch.object(f, "CLOUD_SHA256", f.sha256(data[f.APP:f.APP+8]).hexdigest()):
        assert f.select_images(data, images) == [(f.APP, dict(images)[f.APP])]
    # Simulate flash reads using tiny fixtures. The real installer always reads 16 MiB.
    with patch.object(f, "SIZE", 8), patch.object(f, "esptool") as tool:
        tool.read_flash.side_effect = [b"12345678", b"12345679"]
        rejects(f.backup, None, "TEST", "fixture1")
        tool.read_flash.side_effect = [b"12345678", b"12345678"]
        assert f.backup(None, "TEST", "fixture2") == b"12345678"
        assert len(list((f.ROOT/"backups").glob("*/backup.json"))) == 1
    with patch.object(f, "esptool") as tool, patch.object(f, "backup", return_value=data), patch("builtins.input", return_value="") as confirm:
        rom = MagicMock(CHIP_NAME="ESP32", secure_download_mode=False)
        rom.read_mac.return_value = bytes(range(6))
        rom.get_secure_boot_enabled.return_value = False
        rom.get_flash_encryption_enabled.return_value = False
        tool.detect_chip.return_value.__enter__.return_value = rom
        tool.run_stub.return_value = rom
        rejects(f.install,"TEST",images)
        rom.CHIP_NAME = "ESP32-S3"
        rom.get_secure_boot_enabled.return_value = True
        rejects(f.install,"TEST",images)
        rom.get_secure_boot_enabled.return_value = False
        tool.detect_flash_size.return_value = "8MB"
        rejects(f.install,"TEST",images)
        tool.detect_flash_size.return_value = "16MB"
        f.install("TEST",images)
        tool.write_flash.assert_not_called()
        confirm.return_value = "FLASH"
        f.install("TEST",images)
        tool.write_flash.assert_called_once()
        tool.verify_flash.assert_called_once()
    (f.FW/"storage.bin").write_bytes(b"invalid")
    rejects(f.load_images)
    (f.FW/"manifest.json").write_bytes(b"{}")
    rejects(f.load_images)
print("PASS offline verification, port selection, board checks, partition guard, upgrade, cancellation, verification and corruption")
