# Third-party software and assets

CubeOS is distributed with the Apache License 2.0 in LICENSE. Keep NOTICE and the notices in individual files. Separate licenses apply to bundled components and resources.

| Source | Use | Attribution and terms |
| --- | --- | --- |
| [Waveshare ESP32-S3-Touch-AMOLED-2.16](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/tree/73a358142681e2aca20a8d7f566864ae3ea98ef2) | Factory base, board configuration, native apps, prompts and UI | Upstream Apache-2.0, see NOTICE and per-file headers |
| Espressif ESP-Brookesia | Runtime from the same revision | Apache-2.0, third_party/brookesia_core/license.txt |
| Espressif ESP-IDF | SDK and bootloader | v6.1.1, licenses/esp-idf-LICENSE.txt and component-specific terms |
| audio_session | Audio service | licenses/audio_session-LICENSE.txt |
| xiaozhi-esp32 | Embedded app integration | MIT, licenses/xiaozhi_esp32-LICENSE.txt |
| Montserrat | Font assets | SIL OFL, licenses/assets-Montserrat-OFL.txt |
| ESP-IDF component registry | Drivers, LVGL, codecs, esp-sr, xiaozhi-fonts and other dependencies | See firmware/dependencies.lock and licenses/README.md in the source repository |
| MinGW-w64 / GCC | Windows preview runtime | GCC Runtime Library Exception and runtime notices in licenses/ where applicable |
| Python tooling | esptool, psutil, Paramiko, optional PyTorch, NumPy and SciPy | Installed separately by the user |

The Firmware archive includes copies of the collected license texts. The Studio and Linux archives contain only companion code and documentation. The Preview executable is a desktop simulation. Windows fonts are provided by the host.

## 发布前核对

原厂语音提示、界面资源、字库及语音模型沿用各自的来源与条款。组件清单中的许可证标记不能单独证明其中每一项资源的再分发权。发布者应核实用途、保留署名，尤其留意 ESP-SR 的芯片使用条件、普惠字体和上游音频资源。外部天气、语音、新闻和 MQTT 服务由用户自行选择并遵守各自条款。
