"""CubeOS 全连接网络演示。运行 python examples/train_fc.py，可用 --seconds 300 延长训练。"""
import argparse
import importlib.util
import math
import os
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def train(seconds):
    import torch
    from torch import nn

    torch.manual_seed(42)
    device = torch.device("cuda:0" if torch.cuda.is_available() else "cpu")
    if device.type == "cuda":
        print("GPU 0:", torch.cuda.get_device_name(0), flush=True)
        torch.set_float32_matmul_precision("high")
        batch = 4096
    else:
        print("CUDA 不可用，使用 CPU 训练。", flush=True)
        torch.set_num_threads(min(4, torch.get_num_threads()))
        batch = 256

    # 固定分类规则，每步生成新样本。标签取决于两组特征间的非线性关系。
    projection = torch.randn(256, 20, device=device) / 16

    def samples(n):
        x = torch.randn(n, 256, device=device)
        a, b = (x @ projection).chunk(2, dim=1)
        return x, (a + 0.5 * b.relu()).argmax(dim=1)

    val_x, val_y = samples(4096)
    model = nn.Sequential(
        nn.Linear(256, 1024), nn.ReLU(),
        nn.Linear(1024, 512), nn.ReLU(),
        nn.Linear(512, 10),
    ).to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=0.001)
    criterion = nn.CrossEntropyLoss()

    print(f"训练 PID {os.getpid()} | 批大小 {batch} | 最短训练时间 {seconds} 秒", flush=True)
    start = time.monotonic()
    next_log = 0
    step = 0
    while True:
        x, y = samples(batch)
        optimizer.zero_grad(set_to_none=True)
        loss = criterion(model(x), y)
        loss.backward()
        optimizer.step()
        step += 1
        elapsed = time.monotonic() - start
        if elapsed < next_log and elapsed < seconds:
            continue
        with torch.no_grad():
            accuracy = (model(val_x).argmax(1) == val_y).float().mean().item()
        value = loss.item()
        if not math.isfinite(value):
            raise RuntimeError("训练损失异常")
        elapsed = time.monotonic() - start
        print(f"{elapsed:6.1f} 秒 | 步数 {step:6d} | 损失 {value:.4f} | "
              f"验证准确率 {accuracy:.2%}", flush=True)
        if elapsed >= seconds:
            break
        next_log += 5
    print("训练完成。", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seconds", type=int, default=125, help="训练时长，至少 120 秒")
    parser.add_argument("--worker", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.seconds < 120:
        parser.error("训练时长至少为 120 秒")
    if args.worker:
        train(args.seconds)
        return 0

    # 使用项目现有启动器记录子进程 PID 和退出码，供 CubeOS Link 读取。
    sys.path.insert(0, str(ROOT / "tools"))
    import cube_job

    python = Path(sys.executable)
    if importlib.util.find_spec("torch") is None:
        parser.error("请在当前 Python 环境中安装 PyTorch，或激活已安装 PyTorch 的环境")
    for name, folder in (("TEMP", "tmp"), ("TMP", "tmp"), ("TORCH_HOME", "torch"),
                         ("CUDA_CACHE_PATH", "cuda")):
        path = ROOT / ".cache" / folder
        path.mkdir(parents=True, exist_ok=True)
        os.environ[name] = str(path)
    print("CubeOS Studio → 训练任务 → 本机 Windows → 启动器退出记录 → GPU 0", flush=True)
    command = [str(python), "-B", str(Path(__file__).resolve()), "--worker", "--seconds", str(args.seconds)]
    return cube_job.run(command, cube_job.record_path())


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.exit(main())
