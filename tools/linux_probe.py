"""Read-only Linux probe. Sent on stdin over a verified SSH connection."""
import json
import os
from pathlib import Path
import subprocess


def identity(p):
    # Start ticks distinguish a recycled PID. Exclude zombie processes.
    info = (p / 'stat').read_text(errors='replace').rsplit(')', 1)[1].split()
    return None if info[0] == 'Z' else p.name + ':' + info[19]


def find(mode, target, proc=Path('/proc'), marker=Path.home()/'.cubeos-job.json'):
    if mode == 'record':
        if not marker.exists():
            return []
        job = json.loads(marker.read_text())
        if type(job['code']) is int:
            return 2 if job['code'] == 0 else 3
        mode, target = 'pid', str(int(job['pid']))
        if not (proc/target).exists():
            return 4
        if job.get('start') and identity(proc/target) != target+':'+job['start']:
            return 4
    sockets = set()
    if mode == 'port':
        for name in ['tcp', 'tcp6']:
            file = proc/'net'/name
            if not file.exists():
                continue
            for line in file.read_text().splitlines()[1:]:
                cols = line.split()
                if cols[3] == '0A' and int(cols[1].split(':')[-1], 16) == int(target):
                    sockets.add('socket:[' + cols[9] + ']')
        if not sockets:
            return []
    found = []
    for p in ([proc/target] if mode == 'pid' else proc.iterdir()):
        try:
            if not p.name.isdigit() or p.name == str(os.getpid()) or not p.exists():
                continue
            if p.stat().st_uid != os.getuid():
                if mode == 'pid':
                    return 5
                continue
            if mode == 'port':
                if not any(os.readlink(fd) in sockets for fd in (p/'fd').iterdir()):
                    continue
            elif mode == 'name':
                args = (p/'cmdline').read_bytes().decode(errors='replace').split('\0')
                if target != (p/'comm').read_text().strip() and not any(
                        os.path.basename(a) == target for a in args if not a.startswith('-')):
                    continue
            key = identity(p)
            if key:
                found.append(key)
        except (FileNotFoundError, ProcessLookupError):
            continue
        except PermissionError:
            if mode == 'pid':
                return 5
    return found if found or not sockets else 5


def probe(config):
    matches = find(config['mode'], config['target'])
    try:
        raw = subprocess.check_output(['nvidia-smi', '-i', str(config['gpu']),
            '--query-gpu=utilization.gpu,memory.used,memory.total,temperature.gpu',
            '--format=csv,noheader,nounits'], stderr=subprocess.DEVNULL, timeout=3)
        values = raw.decode().strip().split(',')
    except (OSError, subprocess.SubprocessError):
        values = []
    if isinstance(matches, list) and len(matches) > 1:
        matches = 6
    return {'match': matches, 'values': values}


if __name__ == '__main__':
    print(json.dumps(probe(OPTIONS)))
