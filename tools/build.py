"""Build the firmware from an activated ESP-IDF shell. Does not open a serial port."""
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
project = root / "firmware"


def main():
    if not os.environ.get("IDF_PATH"):
        sys.exit("Open an activated ESP-IDF 6.1.1 shell first.")
    idf = Path(os.environ["IDF_PATH"]) / "tools" / "idf.py"
    if not idf.is_file():
        sys.exit("Invalid IDF_PATH")
    env = dict(os.environ, IDF_TARGET="esp32s3", PYTHONUTF8="1")
    env.setdefault("ESP_IDF_VERSION", "6.1")
    env.setdefault("IDF_VERSION", "6.1.1")

    def run(*args):
        subprocess.run([sys.executable, str(idf), *args], cwd=project, env=env, check=True)

    run("bmgr", "-b", "esp32_s3_touch_amoled_2_16")
    run("build")


if __name__ == "__main__":
    main()
