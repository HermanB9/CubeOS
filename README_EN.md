# CubeOS

[简体中文](README.md) · [Gallery](screenshots/README.md) · [Flashing guide](docs/FLASH.md) · [Changelog](CHANGELOG.md)

A desktop clock and training monitor for the **Waveshare ESP32-S3-Touch-AMOLED-2.16**. Rotate the cube to check system load, watch a training job or use the shortcut pad. A pixel cat types while the job runs and reacts to its exit code.

<p align="center">
  <img src="screenshots/00.png" width="31%" alt="Clock">
  <img src="screenshots/31.png" width="31%" alt="Training">
  <img src="screenshots/11.png" width="31%" alt="Tilt maze">
</p>

## Try v2.5.0

Choose the appropriate file from the repository's Releases section. Use SHA256SUMS.txt to verify downloads. The interface is primarily in Chinese.

| Asset | Use |
| --- | --- |
| CubeOS-Preview-v2.5.0.exe | Windows simulator. Drag to swipe, press 2 for a mock job and C to change its state. |
| CubeOS-Firmware-v2.5.0.zip | Six flash images and an interactive Python installer. Check the exact model, 16 MiB flash and matching partition table before installing. |
| CubeOS-Studio-v2.5.0.zip | Windows dashboard, LAN pairing, SSH monitoring and optional MQTT publishing. |
| CubeOS-Linux-v2.5.0.zip | A standalone Linux publisher for a server that stays online when your PC is off. |

Extract the firmware archive separately. Follow [the installer guide](docs/FLASH.md) to verify the files offline, back up the device twice and review the write plan. A blank or incompatible partition table stops installation.

## Connect a workstation

Extract Studio. Use Python 3.10+ and run the commands below in that directory.

```powershell
python -m pip install -r requirements.txt
python -B tools/cube_link.py
```

Open [Studio](http://127.0.0.1:49322/) on the same computer. Under 配对 choose the local IPv4 address and generate the pairing file. Copy `.private/CubeOS/config.json` to `/CubeOS/config.json` on the TF card and reboot. Merge the two PC fields if a weather configuration already exists. Use a trusted LAN. Keep the private directory, backups and card contents out of Git.

![Mock Studio session](screenshots/studio.png)

Under 训练任务 select a PID, process name, listening TCP port or the exit-record mode. In a PyTorch environment, run `python examples/train_fc.py` for a synthetic two-minute job. GPU metrics require nvidia-smi. An unobserved exit is reported as unknown. See [Windows and SSH](docs/MONITOR.md) for details.

For remote networks use 跨网监控 with a trusted MQTT TLS broker and separate publisher and subscriber credentials. Copy only cloud.json to the board and give each Linux agent its own gpuN.json. On Linux run `chmod 600 gpu1.json` then `python3 cube_server.py --config gpu1.json --pid 12345` with your real PID. [Cloud setup](docs/CLOUD.md) covers ACLs, GPU selection and exit recording. Shortcut commands are LAN-only.

## Build

Use an activated ESP-IDF 6.1.1 shell. The first build needs registry access for missing dependencies. From the repository root run the following commands.

```sh
python -m pip install esp-bmgr-assist==0.8.5
python tools/build.py
python tools/package.py --firmware-only
```

See [Build and tests](docs/BUILD.md) for Windows simulation and packaging. This independent adaptation retains upstream notices. Three sample MP3 files are omitted from the public build. See [LICENSE](LICENSE), [NOTICE](NOTICE) and [third-party terms](THIRD_PARTY.md).
