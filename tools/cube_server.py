"""Standalone Linux agent. No extra Python packages or Windows relay required."""
import argparse
import json
from pathlib import Path
import sys
import threading

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cube_cloud as cloud
import linux_probe


class LinuxReport:
    def __init__(self, options):
        self.options = options
        self.state = 0
        self.prev = None

    def __call__(self):
        try:
            result = linux_probe.probe(self.options)
            match = result['match']
            if isinstance(match,int):
                self.state = match
            elif match:
                self.state = 1
            elif self.state == 1:
                self.state = 4
            elif self.state in (5,6):
                self.state = 0
            out = dict(remote=1,state=self.state)
            for key, job, raw in zip(('gpu','vram','total','tgpu'),('jg','jm','js','jt'),result['values']):
                try:
                    out[key] = out[job] = round(float(raw))
                except (ValueError,OverflowError):
                    pass
            try:
                vals = list(map(int,Path('/proc/stat').read_text().splitlines()[0].split()[1:9]))
                now = sum(vals),sum(vals[3:5])
                if self.prev and now[0]>self.prev[0]:
                    out['cpu'] = round(100*(1-(now[1]-self.prev[1])/(now[0]-self.prev[0])))
                self.prev = now
                mem = {line.split(':')[0]:int(line.split()[1]) for line in
                       Path('/proc/meminfo').read_text().splitlines() if line.startswith(('MemAvailable:', 'MemTotal:'))}
                out['mem'] = round(100*(1-mem['MemAvailable']/mem['MemTotal']))
            except (OSError,KeyError,IndexError,ValueError,ZeroDivisionError):
                pass
            return out
        except (OSError,ValueError,KeyError,TypeError,IndexError):
            return dict(remote=1,state=5)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--config',type=Path,required=True)
    p.add_argument('--gpu',type=int,default=0,choices=range(64),metavar='0..63')
    modes = p.add_mutually_exclusive_group(required=True)
    modes.add_argument('--record', action='store_true')
    modes.add_argument('--pid',type=int)
    modes.add_argument('--name')
    modes.add_argument('--port',type=int)
    args = p.parse_args()
    if not sys.platform.startswith('linux'):
        p.error('Linux required')
    mode = next(k for k in ('pid','name','port','record') if getattr(args,k) is not None)
    value = getattr(args,mode)
    if ((mode=='port' and not 1<=value<=65535) or (mode=='pid' and value<=0)
            or (mode=='name' and (not value or '/' in value))):
        p.error('Invalid target')
    if args.config.stat().st_mode & 0o077:
        p.error('Restrict the config to its owner with chmod 600')
    cfg = json.loads(args.config.read_text('utf-8'))
    if cfg['source'] not in cloud.SOURCES[1:]:
        p.error('Use the server publisher configuration')
    sample = LinuxReport(dict(mode=mode,target=str(value),gpu=args.gpu))
    cloud.run(cfg,sample,threading.Event(),lambda s:print(s,flush=True))


if __name__=='__main__':
    try:
        main()
    except KeyboardInterrupt:
        pass
    except (OSError, KeyError, TypeError, ValueError):
        sys.exit('Check publisher configuration and permissions.')
