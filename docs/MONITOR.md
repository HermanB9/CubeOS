# CubeOS Studio · Windows 监控

解压 Studio 包后，在所在目录用 Python 3.10 或更高版本运行以下命令。已有 Python 环境时也可直接安装依赖。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -B tools/cube_link.py
```

双击 CubeOS-Link.cmd 时优先使用已激活的环境，也可以用 CUBEOS_PYTHON 指定解释器路径。启动后手动打开 http://127.0.0.1:49322/ 并保持窗口运行。跨网络配置见 [CLOUD.md](CLOUD.md)。

竖直放置，正向看表盘，顺时针 90° 看电脑性能，倒置看训练，逆时针 90° 用快捷键。稳定约半秒后切换。工作台顶部可锁定方向，底部标签或横滑进入游戏等其他页面。平放时从菜单的电脑入口进入。只有表盘与工作台参与转向，避免干扰迷宫等体感游戏。

### 局域网首次使用

1. 在 解压目录双击 `CubeOS-Link.cmd`，浏览器打开 [CubeOS Studio](http://127.0.0.1:49322/)。使用现有 Python、psutil，远程时使用 Paramiko。无需把服务器密码发给任何人。关闭助手用 Ctrl+C。不要同时运行旧版 cube_pc.py serve。
2. 在「配对」选择电脑与方块同网段的 IPv4。生成的 `.private/CubeOS/config.json` 保存在助手目录。若之前已配对，沿用同一份文件即可。新配对或电脑 IP 有变化时，将文件复制到 TF 卡的 `/CubeOS/config.json`。若有原配置，只合并 pc_ip 和 pc_key，使用 UTF-8，文件控制在 1099 字节内。重启方块。
3. 让双方连接同一个可信局域网。需要时仅在专用网络允许 UDP 49321。Studio 只监听本机 127.0.0.1。方块与 Link 使用 HMAC-SHA256 验证消息，指标没有加密。密钥和设置不随发布包分发。停用助手即可停止响应。
4. 「训练任务」选来源和识别方式，填写监控目标，选择显卡编号，点击「应用配置」。没接板也能在 Studio 先看状态。

### 训练监控

- 已有训练进程首选主进程 PID。按文件名如 `train.py` 或 `trainer.exe` 可跟踪多次运行，多个匹配时改用 PID。监听端口只适用于提供 TCP 服务的程序。进程监控按登录用户筛选，采集整张显卡的占用、显存和温度。多卡从 0 编号，按 nvidia-smi 的编号选择。单次采样间隔内启动又退出的短任务，建议用下方启动器。
- 远程选 Linux SSH，填写服务器 IP、SSH 端口、用户名、已核实的服务器主机密钥 SHA256 指纹和本次连接密码，或用 SSH Agent。指纹须从管理员或可信服务器控制台取得，并与 SSH 协商的密钥类型一致。登录信息不会发给方块，密码不写入配置文件。重启 Link 或再次应用配置后需要重新提供密码。远程主机需允许执行 python3，探针从标准输入运行，不在服务器安装服务。读取当前用户的 /proc 进程信息及所选 GPU。
- 看到进程时猫咪打字，等待时睡觉。Windows 能拿到退出码时，0 欢呼，非零举红牌。普通 SSH 轮询只能判断进程是否存在，消失会显示结果未知。断网或权限不足不会判定成功。退出码只代表被监控进程，不能证明模型质量或后台子任务已成功。
- 需要记录退出码时，在训练机器上使用 `tools/cube_job.py` 启动原来的前台命令，并选择「启动器退出记录」。远程时自行把这一个文件放到服务器。一次跟踪一个任务，始终显示最后一次记录。本机写入 助手目录下的 `.private/job.json`，Linux 写入远程用户的 `~/.cubeos-job.json`。原训练代码无需修改。

```powershell
python tools\cube_job.py python train.py
```

```bash
python3 cube_job.py python3 train.py
```

### 性能、游戏、快捷键

CPU 和内存来自系统计数器，网络与磁盘为整机读写速率。Windows CPU 温度需要可用的 LibreHardwareMonitor 或 OpenHardwareMonitor WMI 数据源和 pywin32。NVIDIA 指标依赖本机现有 nvidia-smi，个别型号可能不返回功耗或风扇。缺失数据显示横线。

游戏页设置进程文件名和持续更新的 PresentMon CSV 路径，可读取 Application 与 MsBetweenPresents 或 FrameTime 列。最多取尾部 128 KiB 内最近 300 帧，至少 100 帧才计算最慢 1% 平均帧时对应的帧率。电脑延迟为方块到 Link 的往返时间。游戏中也能看到训练状态。

九宫格默认关闭，只启用自己信任的动作。应用一至三只接受在 Studio 本机配置的 .exe 路径。方块发送位置编号与短时单次票据，无法发送自定义命令。请保管好配对密钥。想撤销控制权限可将九格全部关闭，取消配对则移除两边配置的 pc_ip、pc_key 并重启。

## 训练演示

在「训练任务」选择本机、启动器退出记录和 GPU 0，点击应用配置。在装有 PyTorch 的环境中进入同一份助手目录，运行 `python examples/train_fc.py`。程序使用合成数据训练约 125 秒，不下载数据集。没有 CUDA 时回退到 CPU，显卡读数可能为空。开发板已配对时进入「电脑 → 训练」观察猫咪状态。
