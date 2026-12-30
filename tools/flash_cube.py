"""Interactive installation and application upgrade for Waveshare ESP32-S3-Touch-AMOLED-2.16."""
from datetime import datetime
from hashlib import sha256
import argparse
import json
import os
from pathlib import Path
import shutil
import sys

import esptool
from serial.tools.list_ports import comports

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / "images"
# The packager embeds the exact manifest digest into the distributed installer.
MANIFEST = None
SIZE = 16 * 1024 * 1024
APP = 0x200000
CLOUD_LENGTH = 7522858
CLOUD_SHA256 = "cd9a80723dd10c01f32da262af605d399ae6f6d1d9c56df566f1a7fc06faee49"
GLASS_LENGTH = 7517098
GLASS_SHA256 = "94d34b15380b4eff3b20de769c604eccece4c260f521b4df2f6b6a2544c28a13"
LIGHT_LENGTH = 6194634
LIGHT_SHA256 = "c4f27e2539c39d330b6e8d7f06a3de49a5dc859a67168908300252bdb21a52b8"
MINIMAL_LENGTH = 6217706
MINIMAL_SHA256 = "762685a67998e3af656c70b06557084201abdbb18452723d10ae18e457340662"
WORKBENCH_LENGTH = 6057722
WORKBENCH_SHA256 = "39d5c8a07e7bb7747ac566eac3ee084ba386b1f999e43a7e416b99edfa93f043"
PREVIOUS_LENGTH = 6018426
BUTTON_LENGTH = 6020682
BUTTON_SHA256 = "f73487f84cf1354e97b09b5696c4a5ff85496c4281b02302bea147740be6d5e4"
PREVIOUS_SHA256 = "1662a7830beb14639a9ab49e5a1ef9359495d8dcfed8e90d5148a1d381a922ad"
FLASH = dict(flash_size="16MB", flash_mode="dio", flash_freq="80m")


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)


def load_images():
    require(MANIFEST is not None, "请先运行 tools/package.py，使用解压后的 Firmware 包安装。")
    meta = (FW / "manifest.json").read_bytes()
    require(sha256(meta).hexdigest() == MANIFEST, "发布版本已变化，请重新核对固件清单。")
    images = []
    for item in json.loads(meta)["images"]:
        data = (FW / item["file"]).read_bytes()
        require(len(data) == item["bytes"] and sha256(data).hexdigest() == item["sha256"],
                "文件校验失败 " + item["file"])
        images.append((int(item["offset"], 0), data))
    return images


def select_port(requested=None):
    ports = list(comports())
    if requested:
        matches = [p.device for p in ports if p.device.casefold() == requested.casefold()]
    else:
        matches = [p.device for p in ports if (p.vid, p.pid) == (0x303A, 0x1001)]
    require(len(matches) == 1, "无法唯一确定目标。用 --port 指定串口。可用串口 " +
            (", ".join(p.device for p in ports) or "无"))
    return matches[0]


def backup(esp, port, mac):
    base = ROOT / "backups"
    base.mkdir(exist_ok=True)
    folder = base / (mac + "-" + datetime.now().strftime("%Y%m%d-%H%M%S-%f"))
    require(shutil.disk_usage(base).free > 3 * SIZE, "备份目录空间不足。")
    folder.mkdir(parents=True, exist_ok=False)
    print("备份目录", folder)
    hashes = []
    for i in (1, 2):
        print(f"正在读取完整 Flash，第 {i}/2 次，请保持连接。", flush=True)
        data = esptool.read_flash(esp, 0, SIZE, flash_size="16MB")
        require(len(data) == SIZE, "读取长度不符。")
        path = folder / f"original-{i}.bin"
        with path.open("xb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        digest = sha256(path.read_bytes()).hexdigest()
        require(digest == sha256(data).hexdigest(), "备份文件回读失败。")
        hashes.append(digest)
    require(hashes[0] == hashes[1], "两份备份不一致，已停止。")
    (folder / "backup.json").write_text(json.dumps(
        dict(port=port, mac=mac, chip="ESP32-S3", size=SIZE, sha256=hashes[0]),
        indent=2), encoding="utf-8")
    print("两份备份一致，SHA-256", hashes[0])
    return data


def select_images(original, images):
    by_address = dict(images)
    table = by_address[0x8000]
    require(original[0x8000:0x8000+len(table)] == table,
            "原机分区表与 CubeOS 不一致。已保留备份，请先核对分区。")
    # This release changes only the application. Do not reinitialize live
    # SPIFFS data or OTA metadata if a known CubeOS version is present.
    app = by_address[APP]
    if original[APP:APP+len(app)] == app:
        return []
    if any(sha256(original[APP:APP+n]).hexdigest() == digest for n,digest in
           ((PREVIOUS_LENGTH,PREVIOUS_SHA256),(BUTTON_LENGTH,BUTTON_SHA256),
            (WORKBENCH_LENGTH,WORKBENCH_SHA256),(MINIMAL_LENGTH,MINIMAL_SHA256),
            (LIGHT_LENGTH,LIGHT_SHA256),(GLASS_LENGTH,GLASS_SHA256),
            (CLOUD_LENGTH,CLOUD_SHA256),
            (7529210,"0b2aabefe24c34e732674ea91cab55717bf3c5b24596b45e081043d73b06065b"))):
        print("已识别上一版 CubeOS，仅更新应用，保留设备设置与存储分区。")
        return [(APP, app)]
    print("未识别为上一版 CubeOS。以下为完整安装所需的差异镜像，若只想升级应用请取消。")
    return [(a, data) for a, data in images if original[a:a+len(data)] != data]


def install(port, images):
    print("检测到目标 USB 串口", port, "，将进入下载模式并先备份。", flush=True)
    with esptool.detect_chip(port) as rom:
        esp = rom
        writing = False
        try:
            require(rom.CHIP_NAME == "ESP32-S3" and not rom.secure_download_mode,
                    "芯片或下载安全模式不符。")
            mac = bytes(rom.read_mac()).hex()
            require(len(mac) == 12 and mac not in ("0"*12, "f"*12), "无法识别设备。")
            require(not rom.get_secure_boot_enabled() and not rom.get_flash_encryption_enabled(),
                    "已启用安全启动或 Flash 加密，请勿继续。")
            esp = esptool.run_stub(rom)
            esptool.attach_flash(esp)
            require(esptool.detect_flash_size(esp) == "16MB", "实际 Flash 容量不是 16 MB。")
            original = backup(esp, port, mac)
            pending = select_images(original, images)
            if not pending:
                print("已安装相同的固件，无需写入。")
                return
            print("将覆盖下列镜像对应的区域，涉及的原有内容会被替换。")
            for addr, data in pending:
                print(f"  {addr:#08x}  {len(data)} bytes")
            print("请确认板型为微雪 ESP32-S3-Touch-AMOLED-2.16。不会整片擦除。")
            if input("确认烧录请输入 FLASH 并回车，直接回车取消 > ").strip() != "FLASH":
                print("已取消，保留原系统及备份。")
                return
            require(bytes(esp.read_mac()).hex() == mac, "设备已变化，请停止。")
            writing = True
            esptool.write_flash(esp, pending, **FLASH)
            esptool.verify_flash(esp, pending, **FLASH)
            writing = False
            print("烧录成功，已写入的镜像均已校验通过。正在重启开发板。")
        finally:
            if not writing:
                esptool.reset_chip(esp)
            else:
                print("写入或校验未完成。请保留备份和报错信息，勿重复写入。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--port", help="Serial port, e.g. COM7 or /dev/ttyACM0")
    mode.add_argument("--check", action="store_true", help="Verify files offline only")
    args = parser.parse_args()
    images = load_images()
    if args.check:
        print(f"OK: {len(images)} images verified offline.")
        return
    print("仅支持微雪 ESP32-S3-Touch-AMOLED-2.16，请核对实物板型。")
    install(select_port(args.port), images)


if __name__ == "__main__":
    try:
        main()
    except (Exception, KeyboardInterrupt) as exc:
        print("操作已停止。", str(exc) or type(exc).__name__)
        sys.exit(1)
