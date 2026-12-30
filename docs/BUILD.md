# 从源码构建

使用 ESP-IDF **v6.1.1** 已激活的 Python 环境和 ESP32-S3 工具链。Windows 建议使用较短的纯英文目录，避免深层构建路径超长。仓库包含 Brookesia 源码和依赖锁文件。首次解析缺失的组件需要访问 ESP Component Registry，已有本地组件时可复用。

在仓库根目录运行。安装命令由使用者自行执行。

```powershell
python -m pip install esp-bmgr-assist==0.8.5
python tools/build.py
python tools/package.py --firmware-only
```

构建脚本在 firmware 目录依次执行 `idf.py bmgr -b esp32_s3_touch_amoled_2_16` 和 `idf.py build`，不访问串口。生成物在 `firmware/build/`，可分发的固件 ZIP 在 `release/`。初次安装参考 [烧录说明](FLASH.md)。在源码中直接运行 flash_cube.py 会提示先打包，因为发布脚本在生成 ZIP 时才固定固件清单的摘要。

## Windows 预览与完整打包

安装支持 C++17 的 MinGW-w64，确保 g++.exe 位于 PATH。在仓库根目录运行以下命令。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/desktop.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/desktop.ps1 -Preview -Capture
python tools/gallery.py
python tools/package.py
```

首条命令编译并运行交互与渲染测试。预览程序仅用于 Windows 桌面。省略 -Capture 即可跳过界面图导出。gallery.py 可选，用于生成本地 BMP 图册。随源码附带的截图在 screenshots/ 中。常规构建不需要重新生成素材。若修改笔画或玻璃算法，可分别运行 tools/glyphs.py 和 tools/glass_material.py，后者依赖 NumPy、SciPy。

## 回归检查

安装根目录两份 requirements 文件中的依赖及 cryptography，在开发环境分别执行下列测试。Windows 的本地 API 测试可能需要访问当前用户的进程列表。SSH、TLS 和 MQTT 使用临时本地测试端。

```powershell
python tests/pc.py
python tests/link.py
python tests/ssh_link.py
python tests/cloud.py
python tests/upgrade.py
python tests/release.py
```

最后两条需要先打包，release.py 需要完整的四个产物。可选浏览器测试需要 Node.js、可解析的 playwright 模块以及已安装的 Edge，运行 `node tests/studio_cloud.cjs`。测试拦截网页请求并提供虚拟指标。

若 bmgr 命令不存在，请检查当前 Python 环境。板级配置会在 components/gen_bmgr_codes 生成，音频输入和输出复用 I²S 时钟线，生成器可能显示 GPIO 复用提示。若并行编译耗尽资源，可进入 firmware 目录用 `ninja -C build -j 4` 继续。发布前请在实际目标板测试，模拟器不覆盖外设。
