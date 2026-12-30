"""CubeOS Link v2. Local Studio, paired LAN and optional cloud telemetry."""
import base64
import csv
import ctypes as ct
import hashlib
import hmac
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
import json
import math
import os
from pathlib import Path
import re
import secrets
import socket
import subprocess
import sys
import threading
import time

import psutil
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import cube_pc as pc
import cube_cloud as cloud
from cube_job import record_path

ROOT = HERE.parent
PRIVATE = ROOT / '.private'
DEFAULT = dict(source='local', mode='off', target='', gpu=0, pcgpu=0, host='', user='',
               ssh=22, fingerprint='', game='', frames='', keys=[0]*9, apps=['']*3)
SYS = Path(os.environ.get('SystemRoot', r'C:\Windows')) / 'System32'


def atomic(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix('.' + secrets.token_hex(8))
    with tmp.open('x', encoding='utf-8') as f:
        json.dump(obj, f, ensure_ascii=False, indent=2)
    os.replace(tmp, path)


def validate(data):
    d = {k: data.get(k, v) for k, v in DEFAULT.items()}
    for k, v in DEFAULT.items():
        if type(d[k]) is not type(v):
            raise ValueError(k)
    if d['source'] not in ('local', 'ssh') or d['mode'] not in ('off','pid','port','name','record'):
        raise ValueError('source')
    if not 0 < d['ssh'] <= 65535 or not all(0 <= d[k] <= 63 for k in ('gpu','pcgpu')):
        raise ValueError('index')
    if d['source'] == 'ssh':
        ipaddress.ip_address(d['host'])
        if not re.fullmatch(r'[\w.@-]{1,80}', d['user']) or not re.fullmatch(
                r'SHA256:[a-zA-Z0-9+/]{43}', d['fingerprint']):
            raise ValueError('identity')
    target = d['target'].strip()
    if d['mode'] in ('pid','port'):
        if not re.fullmatch('[0-9]{1,10}',target) or not 0 < int(target) <= (65535 if d['mode']=='port' else 4294967295):
            raise ValueError('target')
        target = str(int(target))
    if d['mode']=='name' and (not target or '/' in target or '\\' in target):
        raise ValueError('name')
    d['target'] = target
    if len(d['keys'])!=9 or any(type(k)!=int or not 0 <= k <= 16 for k in d['keys']):
        raise ValueError('keys')
    if len(d['apps'])!=3:
        raise ValueError('apps')
    for i, name in enumerate(d['apps'] + [d['frames']]):
        if not isinstance(name,str):
            raise ValueError('path')
        if not name and i+14 not in d['keys']:
            continue
        suffix = '.csv' if i==3 else '.exe'
        if not re.match(r'^[a-zA-Z]:[\\/]', name) or Path(name).suffix.lower()!=suffix:
            raise ValueError('path')
        if i<3 and not Path(name).is_file():
            raise ValueError('file')
    return d


def numbers(values):
    result = []
    for v in values:
        try:
            result.append(max(-1, min(round(float(v)), 1000000)))
        except (ValueError, OverflowError, TypeError):
            result.append(-1)
    return result


def gpu(index):
    try:
        raw = subprocess.check_output([str(SYS/'nvidia-smi.exe'), '-i', str(index),
            '--query-gpu=utilization.gpu,memory.used,memory.total,temperature.gpu,power.draw,fan.speed',
            '--format=csv,noheader,nounits'], text=True, stderr=subprocess.DEVNULL,
            timeout=3, creationflags=subprocess.CREATE_NO_WINDOW)
        return numbers(raw.strip().split(','))
    except (OSError, subprocess.SubprocessError):
        return []


def cpu_temperature():
    # Prefer the CPU package. ACPI thermal zones often describe the mainboard.
    try:
        import pythoncom
        from win32com.client.dynamic import Dispatch
    except ImportError:
        return -1
    pythoncom.CoInitialize()
    try:
        for ns in ('LibreHardwareMonitor', 'OpenHardwareMonitor'):
            try:
                svc = Dispatch('WbemScripting.SWbemLocator').ConnectServer('.', 'root\\'+ns)
                query = "SELECT Name,Value,Identifier FROM Sensor WHERE SensorType='Temperature'"
                sensors = [(str(s.Name).lower(), round(float(s.Value))) for s in svc.ExecQuery(query)
                           if 'cpu' in str(s.Identifier).lower() and s.Value is not None]
                package = [v for name,v in sensors if 'package' in name or 'tctl' in name]
                if sensors:
                    return max(package or [v for _,v in sensors])
            except (pythoncom.com_error, AttributeError, ValueError, TypeError):
                continue
    finally:
        pythoncom.CoUninitialize()
    return -1


def frametimes(path, game):
    if not path or not game or time.time()-os.stat(path).st_mtime>5:
        return {}
    with open(path, 'rb') as f:
        header = next(csv.reader([f.readline(8192).decode('utf-8-sig')]))
        pos = f.tell()
        if f.seek(0,2)-pos>131072:
            f.seek(-131072,2)
            f.readline()
        else:
            f.seek(pos)
        rows = csv.DictReader(f.read(131072).decode(errors='replace').splitlines(), header)
        times = []
        for row in rows:
            if (row.get('Application') or '').lower()!=game.lower():
                continue
            try:
                ms = float(row.get('MsBetweenPresents') or row.get('FrameTime') or '')
                if 0.1 <= ms < 10000:
                    times.append(ms)
            except ValueError:
                continue
    times = times[-300:]
    if not times:
        return {}
    worst = sorted(times, reverse=True)[:math.ceil(len(times)/100)]
    return dict(fps=round(1000*len(times)/sum(times)),
                low=round(1000*len(worst)/sum(worst)) if len(times)>=100 else -1)


def local_matches(mode, target):
    if mode=='record':
        path = record_path()
        if not path.exists():
            return []
        job = json.loads(path.read_text())
        if type(job['code']) is int:
            return 2 if job['code']==0 else 3
        try:
            if psutil.Process(job['pid']).create_time()>job['time']+1:
                return 4
        except psutil.NoSuchProcess:
            return 4
        target,mode = str(job['pid']),'pid'
    if mode=='port':
        ids = {s.pid for s in psutil.net_connections('tcp')
               if s.status==psutil.CONN_LISTEN and s.laddr.port==int(target)}
    elif mode=='pid':
        ids = {int(target)}
    else:
        ids = set(psutil.pids())
    result = []
    me = psutil.Process().username()
    for pid in ids:
        if not pid or pid==os.getpid():
            continue
        try:
            p = psutil.Process(pid)
            if p.username()!=me:
                if mode!='name':
                    return 5
                continue
            if mode=='name' and p.name().lower()!=target.lower():
                if not any(os.path.basename(arg).lower()==target.lower() for arg in p.cmdline()[1:] if not arg.startswith('-')):
                    continue
            result.append((pid, p.create_time()))
            if len(result)>1:
                return 6
        except psutil.NoSuchProcess:
            pass
        except psutil.AccessDenied:
            if mode!='name':
                return 5
    return result


class Tracker:
    def __init__(self):
        self.key, self.handle, self.state = None, None, 0

    def close(self):
        if self.handle:
            ct.windll.kernel32.CloseHandle(ct.c_void_p(self.handle))
            self.handle = None

    def update(self, match, local=False):
        if type(match) is int:
            if match in (2,3,4,6):
                self.close()
                self.state, self.key = match, None
            return match
        if match:
            if self.key!=match[0]:
                self.close()
                self.key = match[0]
                if local and os.name=='nt':
                    api = ct.windll.kernel32
                    api.OpenProcess.restype = ct.c_void_p
                    self.handle = api.OpenProcess(0x101000, False, self.key[0])
            self.state = 1
        elif self.key:
            self.state = 4
            if self.handle:
                api = ct.windll.kernel32
                code = ct.c_ulong()
                h = ct.c_void_p(self.handle)
                if api.WaitForSingleObject(h, 0)==0 and api.GetExitCodeProcess(h, ct.byref(code)):
                    self.state = 3 if code.value else 2
            self.close()
            self.key = None
        elif self.state==6:
            self.state = 0
        return self.state


class Remote:
    client = None

    def close(self):
        if self.client:
            self.client.close()
            self.client = None

    def sample(self, d, password):
        import paramiko
        if not self.client:
            class Pin(paramiko.MissingHostKeyPolicy):
                def missing_host_key(self, client, hostname, key):
                    digest = hashlib.sha256(key.asbytes()).digest()
                    fp = 'SHA256:' + base64.b64encode(digest).decode().rstrip('=')
                    if not hmac.compare_digest(fp, d['fingerprint']):
                        raise ValueError('Host key mismatch')
            self.client = paramiko.SSHClient()
            self.client.set_missing_host_key_policy(Pin())
            self.client.connect(d['host'], port=d['ssh'], username=d['user'], password=password or None,
                                timeout=5, banner_timeout=6, auth_timeout=6, allow_agent=not password,
                                look_for_keys=False)
        args = {k:d[k] for k in ('mode','target','gpu')}
        stdin, stdout, stderr = self.client.exec_command('python3 -',timeout=7)
        try:
            stdin.write('OPTIONS = ' + ascii(args) + '\n' + (HERE/'linux_probe.py').read_text('utf-8'))
            stdin.channel.shutdown_write()
            line = stdout.readline(2048)
            response = json.loads(line)
            return response['match'], numbers(response['values'][:4])
        finally:
            stdout.channel.close()


def execute(code, apps):
    shortcuts = {1:[0xad],2:[0xae],3:[0xaf],4:[0xb1],5:[0xb3],6:[0xb0],
                 7:[0x5b,0x10,0x53],8:[0x5b,0x44],9:[0x11,0x10,0x1b]}
    if code in shortcuts:
        keys = shortcuts[code]
        for key in keys:
            ct.windll.user32.keybd_event(key, 0, 0, 0)
        for key in reversed(keys):
            ct.windll.user32.keybd_event(key, 0, 2, 0)
    elif code in (10,11):
        subprocess.Popen([str(SYS/('calc.exe' if code==10 else 'notepad.exe'))])
    elif code in (12,13):
        os.startfile(str(Path.home() if code==12 else ROOT))
    elif 14<=code<=16:
        path = Path(apps[code-14])
        subprocess.Popen([str(path)],cwd=path.parent)
    else:
        return False
    return True


class Bridge:
    def __init__(self, key, perform=execute):
        self.key, self.perform = key, perform
        self.tickets = {}
        self.last = -10

    def reply(self, buf, ip, stats, config, now):
        if len(buf) not in (48,81) or len(self.key)!=32:
            return
        if not hmac.compare_digest(buf[-32:], hmac.digest(self.key,buf[:-32],'sha256')):
            return
        keys = config['keys']
        self.tickets = {k:v for k,v in self.tickets.items() if v[0]>now}
        ack = 0
        if len(buf)==81:
            slot = buf[16]-1
            ticket = self.tickets.pop(buf[17:49], None)
            if (ticket and ticket[1]==ip and ticket[2]==config and 0<=slot<9 and
                    keys[slot] and now-self.last>=0.35):
                self.last = now
                try:
                    ack = int(self.perform(keys[slot], config['apps']))
                except OSError:
                    pass
        token = secrets.token_hex(16)
        if len(self.tickets)<64:
            self.tickets[token.encode()] = now+7, ip, config
        body = buf[:16] + json.dumps(dict(stats,keys=keys,ticket=token,ack=ack),
                                    separators=(',',':'),allow_nan=False).encode()
        return body+hmac.digest(self.key,body,'sha256')


def addresses():
    result = set()
    for group in psutil.net_if_addrs().values():
        for addr in group:
            if addr.family==socket.AF_INET:
                try:
                    result.add(pc.private_ip(addr.address))
                except ValueError:
                    pass
    return sorted(result)


class Link:
    def __init__(self, private=PRIVATE):
        self.private = private
        self.settings = private/'studio.json'
        self.config = validate(json.loads(self.settings.read_text('utf-8')) if self.settings.exists() else {})
        self.password = ''
        self.generation = 0
        self.lock = threading.RLock()
        self.metrics, self.job = {}, {'state':5}
        self.error = ''
        self.pc_at = self.job_at = self.last_seen = -100
        self.ip = ''
        self.status = '等待配对'
        self.ready = self.config['source']=='local'
        self.csrf = secrets.token_hex(24)
        self.stop = threading.Event()
        self.cloud_path = private/'cloud_settings.json'
        self.cloud = json.loads(self.cloud_path.read_text('utf-8')) if self.cloud_path.exists() else {}
        self.cloud_stop = threading.Event()
        self.cloud_status = ''

    def save_cloud(self, data):
        with self.lock:
            if data.get('enabled') is False:
                cfg = dict(self.cloud,enabled=False)
            elif data.get('enabled') is True:
                cfg = dict(cloud.pairing(data,self.cloud),enabled=True)
                for source in cfg['keys']:
                    if source!='pc':
                        atomic(self.private/(source+'.json'), cloud.publisher(cfg,source))
                atomic(self.private/'CubeOS'/'cloud.json',cloud.board(cfg))
            else:
                raise ValueError('enabled')
            atomic(self.cloud_path,cfg)
            self.cloud_stop.set()
            self.cloud_stop = threading.Event()
            self.cloud = cfg
            self.cloud_status = ''

    def cloud_info(self):
        info = {k:self.cloud[k] for k in ('host','port','user','reader','pc','servers','group','enabled')
                if k in self.cloud}
        if not info.get('enabled'):
            info['status'] = '云端未启用'
        elif not info['pc']:
            info['status'] = '由 Linux 服务器独立上报'
        else:
            info['status'] = self.cloud_status or '等待连接'
        return info

    def publish(self):
        while not self.stop.wait(.3):
            with self.lock:
                cfg,event = self.cloud,self.cloud_stop
            if not cfg.get('enabled') or not cfg.get('pc'):
                continue
            def status(message):
                with self.lock:
                    if cfg is self.cloud:
                        self.cloud_status = message
            try:
                cloud.run(cloud.publisher(cfg,'pc'),self.report,event,status)
            except (KeyError,ValueError,TypeError):
                status('请检查云端配置')
                event.wait(5)

    def save(self, data):
        config = validate(data)
        password = data.get('password','')
        if not isinstance(password,str):
            raise ValueError('password')
        with self.lock:
            atomic(self.settings, config)
            self.config = config
            self.password = password if config['source']=='ssh' else ''
            self.generation += 1
            self.ready = True
            self.pc_at = self.job_at = -100
            self.error = ''

    def pair(self, ip):
        if ip not in addresses():
            raise ValueError('ip')
        with self.lock:
            path = pc.config_file(self.private)
            if path.exists():
                data = json.loads(path.read_text(encoding='utf-8-sig'))
                if len(bytes.fromhex(data['pc_key']))!=32:
                    raise ValueError('key')
                data.update(pc_ip=pc.private_ip(ip))
                atomic(path,data)
            else:
                pc.pair(self.private,ip)

    def report(self):
        now = time.monotonic()
        with self.lock:
            out = dict(self.metrics) if now-self.pc_at<10 else {}
            if now-self.job_at<12:
                out.update(self.job)
            else:
                out['state'] = 5
            out['remote'] = int(self.config['source']=='ssh')
            return out

    def snapshot(self):
        with self.lock:
            return dict(config=self.config,cloud=self.cloud_info(),stats=self.report(),ip=self.ip,ips=addresses(),
                        status=self.status,connected=time.monotonic()-self.last_seen<8,
                        problem=self.error,ready=self.ready)

    def computer(self):
        prev = None
        temperature, check_at = -1, 0
        psutil.cpu_percent()
        while not self.stop.wait(1):
            d = self.config
            try:
                info = dict(cpu=round(psutil.cpu_percent()),mem=round(psutil.virtual_memory().percent))
                net, disk = psutil.net_io_counters(),psutil.disk_io_counters()
                now = time.monotonic()
                if net and disk:
                    totals = (net.bytes_recv,net.bytes_sent,disk.read_bytes,disk.write_bytes)
                    if prev:
                        dt = max(.01,now-prev[0])
                        info.update({k:max(0,round((a-b)/1024/dt)) for k,a,b in zip(
                            ('rx','tx','read','write'),totals,prev[1])})
                    prev = now,totals
                info.update(zip(('gpu','vram','total','tgpu','watts','fan'),gpu(d['pcgpu'])))
                if os.name=='nt' and now>=check_at:
                    try:
                        temperature = cpu_temperature()
                    except Exception:
                        temperature = -1
                    check_at = now+(5 if temperature>=0 else 90)
                if temperature>=0:
                    info['tcpu'] = temperature
                elif hasattr(psutil, 'sensors_temperatures'):
                    for k, values in psutil.sensors_temperatures().items():
                        if k in ('coretemp','k10temp','zenpower') and values:
                            info['tcpu'] = round(max(t.current for t in values))
                if d['game']:
                    starts = [p.info['create_time'] for p in psutil.process_iter(['name','create_time'])
                              if (p.info['name'] or '').lower()==d['game'].lower() and p.info['create_time']]
                    if starts:
                        info['minutes'] = max(0,int((time.time()-min(starts))/60))
                        try:
                            info.update(frametimes(d['frames'], d['game']))
                        except (OSError, ValueError, csv.Error, StopIteration):
                            pass
                with self.lock:
                    if d is self.config:
                        self.metrics,self.pc_at = info,time.monotonic()
            except (OSError,psutil.Error,ValueError,RuntimeError):
                continue

    def monitor(self):
        tracker, remote, version = Tracker(), Remote(), -1
        retry = 0
        try:
            while not self.stop.wait(.8):
                with self.lock:
                    d, pwd, gen, ready = self.config,self.password,self.generation,self.ready
                if gen!=version:
                    tracker.close()
                    remote.close()
                    tracker, version, retry = Tracker(),gen,0
                if not ready or time.monotonic()<retry:
                    continue
                err, vals, state = '', [], 0
                try:
                    if d['source']=='ssh' and d['mode']!='off':
                        match, vals = remote.sample(d,pwd)
                        state = tracker.update(match)
                        retry = time.monotonic()+1.3
                    elif d['source']=='local':
                        if d['mode']!='off':
                            state = tracker.update(local_matches(d['mode'],d['target']),True)
                        if d['gpu']==d['pcgpu']:
                            current = self.report()
                            vals = [current.get(k,-1) for k in ('gpu','vram','total','tgpu')]
                        else:
                            vals = gpu(d['gpu'])
                except Exception as exc:
                    remote.close()
                    state = 5
                    err = '监控失败 · ' + type(exc).__name__
                    retry = time.monotonic()+4
                    if d['source']=='ssh' and type(exc).__name__ in (
                            'AuthenticationException','BadAuthenticationType','ValueError','ModuleNotFoundError'):
                        with self.lock:
                            if gen==self.generation:
                                self.ready = False
                                self.password = ''
                with self.lock:
                    if gen==self.generation:
                        self.job = dict(zip(('jg','jm','js','jt'),vals),state=state)
                        self.job_at,self.error = time.monotonic(),err
        finally:
            tracker.close()
            remote.close()

    def udp(self):
        path = pc.config_file(self.private)
        while not self.stop.wait(.4):
            if not path.exists():
                self.stop.wait(1)
                continue
            try:
                stamp = path.stat().st_mtime_ns
                data = json.loads(path.read_text('utf-8-sig'))
                ip = pc.private_ip(data['pc_ip'])
                key = bytes.fromhex(data['pc_key'])
                if len(key)!=32:
                    raise ValueError('key')
                bridge = Bridge(key)
                with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
                    sock.bind((ip,pc.PORT))
                    sock.settimeout(.8)
                    self.ip, self.status = ip,'等待方块连接'
                    while not self.stop.is_set() and path.stat().st_mtime_ns==stamp:
                        try:
                            buf,addr = sock.recvfrom(1024)
                        except socket.timeout:
                            continue
                        try:
                            pc.private_ip(addr[0])
                        except ValueError:
                            continue
                        with self.lock:
                            now = time.monotonic()
                            response = bridge.reply(buf,addr[0],self.report(),self.config,now)
                        if response:
                            self.last_seen = now
                            sock.sendto(response,addr)
            except (ValueError, KeyError, OSError, TypeError):
                self.ip, self.status = '', '检查配对配置、网卡或 UDP 49321 占用'
                self.stop.wait(2)


def studio(link, port=49322):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*args):
            pass

        def send(self,code,data,kind='application/json'):
            body = data.encode() if isinstance(data,str) else json.dumps(data).encode()
            self.send_response(code)
            self.send_header('Content-Type',kind+'; charset=utf-8')
            self.send_header('Content-Length',str(len(body)))
            self.send_header('Cache-Control','no-store')
            self.send_header('X-Frame-Options','DENY')
            self.send_header('Content-Security-Policy',"default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'")
            self.end_headers()
            self.wfile.write(body)

        def allowed(self):
            host = '127.0.0.1:'+str(self.server.server_port)
            return self.headers.get('Host')==host and self.headers.get('Origin','http://'+host)=='http://'+host

        def do_GET(self):
            if not self.allowed():
                return self.send(403,{})
            if self.path=='/':
                return self.send(200,(HERE/'studio.html').read_text('utf-8').replace('__TOKEN__',link.csrf),'text/html')
            if self.path=='/api':
                return self.send(200,link.snapshot())
            return self.send(404,{})

        def do_POST(self):
            if not self.allowed() or not secrets.compare_digest(self.headers.get('X-Cube',''),link.csrf):
                return self.send(403,{})
            try:
                n = int(self.headers.get('Content-Length','0'))
                if not 0<n<=16384:
                    raise ValueError('size')
                obj = json.loads(self.rfile.read(n))
                if self.path=='/save':
                    link.save(obj)
                elif self.path=='/cloud':
                    link.save_cloud(obj)
                elif self.path=='/pair':
                    link.pair(obj['ip'])
                else:
                    return self.send(404,{})
                self.send(200,{'ok':True})
            except (ValueError, TypeError, AttributeError, OSError, KeyError):
                self.send(400,{'ok':False})

    return ThreadingHTTPServer(('127.0.0.1',port),Handler)


if __name__=='__main__':
    link = Link()
    with studio(link) as server:
        for task in (link.computer,link.monitor,link.udp,link.publish):
            threading.Thread(target=task,daemon=True).start()
        print('CubeOS Studio   http://127.0.0.1:49322/   |   Ctrl+C to stop')
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            link.stop.set()
            link.cloud_stop.set()
