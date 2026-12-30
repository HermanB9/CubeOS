# CubeOS v2.5.0 · 固件安装

仅适用于微雪 **ESP32-S3-Touch-AMOLED-2.16**，480 × 480、16 MiB Flash、8 MiB PSRAM。芯片型号和容量无法唯一确定开发板。请先核对背面丝印，关闭串口监视器，拔掉其他开发板。使用可传数据的 USB 线。请勿在电源不稳定时烧录。

1. 下载并完整解压 `CubeOS-Firmware-v2.5.0.zip` 到可写目录。下列命令均在**解压后的目录**执行。GitHub 的 Source code 压缩包只包含源代码。
2. 使用 Python 3.10+。Windows 可在 PowerShell 运行以下命令。第一条会安装烧录工具依赖，已有匹配环境时可以跳过。

```powershell
python -m pip install -r requirements-flash.txt
python tools/flash_cube.py --check
```

3. 看到六个镜像校验成功后，双击 `Flash-CubeOS.cmd` 或用命令指定实际端口。Linux 用相同的 Python 脚本，端口例如 `/dev/ttyACM0`。

```powershell
python tools/flash_cube.py --port COM7
```

4. 未指定端口时只自动选择唯一的 Espressif USB JTAG/串口设备。工具会进入下载模式，检查芯片、容量、加密及安全启动，然后读取两次完整 Flash。请预留至少 50 MiB。两份备份分别保存在本包下的 `backups/`，可能含有密码，切勿上传。烧录前请另行保存 TF 卡和重要数据。
5. 核对待写地址。输入大写 `FLASH` 才开始写入，直接回车取消。写入后自动回读校验并重启。遇到写入或校验失败时请记录错误，保留原始备份，停止反复烧录。

| 地址 | 内容 |
| --- | --- |
| 0x0 | Bootloader |
| 0x8000 | 分区表 |
| 0x10D000 | OTA 初始数据 |
| 0x110000 | ESP-SR 语音模型 |
| 0x200000 | 应用和表情包 |
| 0xA00000 | SPIFFS 资源，覆盖会替换其中的旧文件 |

**分区表不一致、空白板、已开启安全启动或 Flash 加密时，安装工具拒绝写入。** 本版只支持相同分区布局。请勿用整片擦除绕过检查。能识别的旧版 CubeOS 只升级应用，其他相同布局固件按差异写入。仅想升级应用时，确认列表只有 `0x200000`。如果应用已相同，工具会跳过写入，不修复其他分区。

开机后先验证触摸、显示、按键与 Wi-Fi。底边上划打开菜单，IO18 单击返回、双击回首页、三击恢复极简表盘。天气配置示例见 `examples/config.example.json`，修改城市和经纬度后以 UTF-8 无 BOM 写入 TF 卡 `/CubeOS/config.json`。已有配对时合并字段并重启。

## English quick start

Check the exact board name and 16 MiB flash size. Extract the Firmware archive, install the requirements above and run the offline check. Replace COM7 with the actual serial port. Two full backups must agree before the installer offers to write. Keep them private. Press Enter to cancel or type FLASH to confirm after reviewing every address. Only matching partition tables are accepted. A full installation may replace SPIFFS files. Do not unplug until verification completes.
