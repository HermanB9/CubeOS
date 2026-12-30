# CubeOS

[English](README_EN.md) · [操作指南](docs/DEVICE.md) · [烧录](docs/FLASH.md) · [监控](docs/MONITOR.md) · [跨网配置](docs/CLOUD.md) · [开发](docs/BUILD.md)

为 **微雪 ESP32-S3-Touch-AMOLED-2.16** 制作的桌面小方块。平时用它看时间，转个方向查看电脑负载或训练进度。训练结束后，像素猫会根据程序退出状态欢呼或举牌。

<p align="center">
  <img src="screenshots/00.png" width="31%" alt="极简时刻">
  <img src="screenshots/31.png" width="31%" alt="训练中的像素猫">
  <img src="screenshots/11.png" width="31%" alt="重力迷宫">
</p>

**v2.5.0** · ESP-IDF 6.1.1 · 480 × 480 AMOLED · 16 MiB Flash · 8 MiB PSRAM

## 从这里开始

在 GitHub 仓库的 **Releases → v2.5.0** 中按需要选择附件。自行编译请看[构建说明](docs/BUILD.md)。下载后可对照 SHA256SUMS.txt 校验文件。

| 需要做什么 | 发布文件 | 第一步 |
| --- | --- | --- |
| 在 Windows 体验 | `CubeOS-Preview-v2.5.0.exe` | 打开后拖动鼠标，按 2 查看训练演示，C 切换猫咪 |
| 安装到开发板 | `CubeOS-Firmware-v2.5.0.zip` | 解压并阅读 [烧录说明](docs/FLASH.md) |
| 监控 Windows 或 SSH 任务 | `CubeOS-Studio-v2.5.0.zip` | [装好依赖](docs/MONITOR.md)，启动 CubeOS-Link.cmd |
| 让 Linux 服务器独立上报 | `CubeOS-Linux-v2.5.0.zip` | [配置 MQTT](docs/CLOUD.md)，把独立凭据交给对应采集器 |

> 仅支持上述型号和匹配的分区布局。安装前会生成两份完整备份，写入前需手动确认。请保护备份和配对文件。未连接开发板时也能运行 Windows 预览。

## 一块屏幕，四个方向

正放看表盘，顺时针转 90° 看电脑性能，倒置看训练，逆时针转 90° 打开快捷键。点工作台右上角可以锁定方向。游戏副屏可显示帧率和延迟。

<p align="center">
  <img src="screenshots/30.png" width="23%" alt="性能">
  <img src="screenshots/32.png" width="23%" alt="正常结束">
  <img src="screenshots/33.png" width="23%" alt="异常退出">
  <img src="screenshots/36.png" width="23%" alt="快捷键">
</p>

- **训练监控**　按 PID、脚本名、监听端口或启动器记录跟踪主进程。显示 GPU 利用率、显存和温度。无法取得退出码时显示结果未知。
- **桌面时钟**　五种表盘、手写数字、浅色玻璃主题、专注计时、日历、天气和相框。
- **体感乐园**　摇骰子、抛硬币、12 关重力迷宫，也可触摸操控。
- **连接方式**　可信局域网可直接配对。跨网使用自备 MQTT over TLS 服务，可接入一台 Windows Link 和三台 Linux 服务器。

<p align="center">
  <img src="screenshots/01.png" width="23%" alt="像素田园">
  <img src="screenshots/05.png" width="23%" alt="应用菜单">
  <img src="screenshots/09.png" width="23%" alt="骰子">
  <img src="screenshots/12.png" width="23%" alt="专注">
</p>

[浏览所有界面](screenshots/README.md) · [Studio 界面](screenshots/studio.png) · [训练示例](examples/train_fc.py) · [天气配置模板](examples/config.example.json)

截图来自桌面模拟器，监控数值为示例。左右滑动切换表盘，底边上划打开菜单，顶边下拉快捷面板。IO18 单击返回、双击回首页、三击恢复默认时钟。

## 源码和许可

固件在 `firmware/`，界面和交互逻辑在 `firmware/main/cube/`，配套工具在 `tools/`。本项目基于 [Waveshare 示例](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16) 独立开发。通用版不包含原厂三首示例 MP3，可在 TF 卡的 music 目录放入自己的音乐。

[版本记录](CHANGELOG.md) · [许可证](LICENSE) · [第三方说明](THIRD_PARTY.md) · [发布检查](docs/RELEASE.md)
