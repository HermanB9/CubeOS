"""Optional, foreground job wrapper. Pass the normal command as separate arguments."""
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import time


def record_path():
    if os.name == 'nt':
        return Path(__file__).resolve().parents[1] / '.private' / 'job.json'
    return Path.home() / '.cubeos-job.json'


def run(command, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    tag = secrets.token_hex(12)
    start = None
    def publish(pid, code):
        temp = path.with_suffix('.' + tag)
        with temp.open('x', encoding='utf-8') as f:
            json.dump(dict(id=tag, pid=pid, code=code, time=time.time(), start=start), f)
        os.replace(temp, path)
    try:
        task = subprocess.Popen(command, shell=False)
    except OSError:
        publish(0, 127)
        raise
    if sys.platform.startswith('linux'):
        try:
            start = (Path('/proc')/str(task.pid)/'stat').read_text(errors='replace').rsplit(')',1)[1].split()[19]
        except (OSError, IndexError):
            pass
    publish(task.pid, None)
    try:
        code = task.wait()
    except KeyboardInterrupt:
        if task.poll() is None:
            task.terminate()
        code = task.wait() or 130
    if json.loads(path.read_text())['id'] == tag:
        publish(task.pid, code)
    return code


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('Usage: python cube_job.py python train.py [args ...]')
    sys.exit(run(sys.argv[1:], record_path()))
