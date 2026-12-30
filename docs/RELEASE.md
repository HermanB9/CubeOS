# v2.5.0 发布检查

源码与下载附件分开维护。仓库根目录就是本文件上一级，切勿从包含个人文件的父目录提交。release 目录默认由 Git 忽略。

1. 按 [BUILD.md](BUILD.md) 构建、打包，运行 tests/upgrade.py 和 tests/release.py。固件单独打包后，发布前仍需运行一次完整打包来更新校验清单。
2. 在目标板测试显示、表盘切换、实体键、音频、TF 卡、体感游戏、Wi-Fi 与跨网重连。桌面测试不覆盖真实硬件。
3. 阅读 [第三方说明](../THIRD_PARTY.md)，确认音频、字体、模型以及依赖许可符合预期的发布范围。检查 Git 待提交文件，排除本地配置、设备备份、构建缓存和真实凭据。
4. 发布时将源码版本标为 `v2.5.0`。将 release 里的三个 ZIP、一个 EXE 和 SHA256SUMS.txt 作为同一版本的附件。不要上传整个工作区。
5. 下载后可在 PowerShell 运行 `Get-FileHash .\CubeOS-Firmware-v2.5.0.zip -Algorithm SHA256` 与清单对照。Linux 可在四个附件同目录执行 `sha256sum -c SHA256SUMS.txt`。

## 可用作发布说明

CubeOS v2.5.0 改进了表盘滑动识别、专注模式触控和局部刷新。支持微雪 ESP32-S3-Touch-AMOLED-2.16。首次使用可先体验 Windows 预览。仅安装固件时下载 Firmware 包，按解压后的 README 完成备份和烧录。跨网监控需自行配置 MQTT over TLS。使用其他分区布局的设备请先停止安装。
