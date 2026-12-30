"""CubeOS Windows sensor bridge. Standard library only. Never executes requests."""
import argparse
import ctypes as ct
import hashlib
import hmac
import ipaddress
import json
import os
from pathlib import Path
import secrets
import socket
import subprocess
import time

PORT = 49321
NETWORKS = tuple(map(ipaddress.ip_network, ['10.0.0.0/8','172.16.0.0/12','192.168.0.0/16']))

def private_ip(host):
    ip = ipaddress.IPv4Address(host)
    if not any(ip in net for net in NETWORKS):
        raise ValueError('Choose a private IPv4 address of this PC.')
    return str(ip)

def config_file(folder):
    return Path(folder) / 'CubeOS' / 'config.json'

def pair(folder, ip):
    path = config_file(folder)
    if not Path(folder).is_dir():
        raise FileNotFoundError(folder)
    settings = json.loads(path.read_text(encoding='utf-8-sig')) if path.exists() else {}
    if 'pc_key' in settings:
        raise ValueError('Already paired. Remove pc_key from your personal copy before changing the key.')
    settings.update(pc_ip=private_ip(ip), pc_key=secrets.token_hex(32))
    path.parent.mkdir(parents=True,exist_ok=True)
    tmp = path.with_suffix('.new')
    with tmp.open('x',encoding='utf-8') as file:
        json.dump(settings,file,ensure_ascii=False,indent=2)
    os.replace(tmp,path)
    return path

def valid_request(request, key):
    return len(request)==48 and len(key)==32 and hmac.compare_digest(
        request[16:], hmac.new(key,request[:16],hashlib.sha256).digest())

def answer(request, key, metrics):
    if not valid_request(request,key):
        return None
    data = request[:16] + json.dumps(metrics, separators=(',',':'),allow_nan=False).encode('ascii')
    return data + hmac.new(key,data,hashlib.sha256).digest()

class Memory(ct.Structure):
    _fields_=[('size',ct.c_uint32),('percent',ct.c_uint32),('fields',ct.c_uint64*7)]

def cpu_ticks():
    idle,kernel,user = ct.c_uint64(),ct.c_uint64(),ct.c_uint64()
    if not ct.windll.kernel32.GetSystemTimes(ct.byref(idle),ct.byref(kernel),ct.byref(user)):
        raise ct.WinError()
    return idle.value, kernel.value+user.value

def cpu_percent(old, new):
    total=new[1]-old[1]
    return max(0,min(100,round((1-(new[0]-old[0])/max(total,1))*100)))

def metrics(cpu):
    mem=Memory()
    mem.size=ct.sizeof(mem)
    if not ct.windll.kernel32.GlobalMemoryStatusEx(ct.byref(mem)):
        raise ct.WinError()
    report={'cpu':cpu,'mem':mem.percent}
    # Query a locally installed NVIDIA driver only. No shells or network commands.
    smi=Path(os.environ.get('SystemRoot',r'C:\Windows'))/'System32'/'nvidia-smi.exe'
    if smi.is_file():
        try:
            raw=subprocess.check_output([str(smi),'--query-gpu=utilization.gpu,temperature.gpu',
                '--format=csv,noheader,nounits'],text=True,stderr=subprocess.DEVNULL,
                timeout=1,creationflags=subprocess.CREATE_NO_WINDOW)
            report['gpu'],report['tgpu']=map(int,raw.splitlines()[0].split(','))
        except (OSError,ValueError,IndexError,subprocess.SubprocessError):
            pass
    return report

def serve(path,device=None):
    if os.name!='nt':
        raise RuntimeError('Run the monitoring process on Windows.')
    cfg=json.loads(path.read_text(encoding='utf-8-sig'))
    pc=private_ip(cfg['pc_ip'])
    key=bytes.fromhex(cfg['pc_key'])
    if len(key)!=32:
        raise ValueError('Invalid pairing key')
    if device is not None:
        device=private_ip(device)
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as udp:
        udp.bind((pc,PORT))
        print(f'CubeOS · {pc}  UDP {PORT}  |  Ctrl+C to exit',flush=True)
        prev=cpu_ticks()
        report={}
        sample_at=last=0.0
        while True:
            try:
                request,addr=udp.recvfrom(2048)
                private_ip(addr[0])
            except (ValueError,ConnectionResetError):
                continue
            now=time.monotonic()
            if (device and addr[0]!=device) or now-last<0.5 or not valid_request(request,key):
                continue
            # Valid requests carry a random, one-time device challenge.
            if now-sample_at>1.4:
                curr=cpu_ticks()
                report=metrics(cpu_percent(prev,curr))
                prev=curr
                sample_at=now
            last=now
            udp.sendto(answer(request,key,report),addr)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(required=True,dest='cmd')
    pair_cmd=sub.add_parser('pair')
    pair_cmd.add_argument('folder',type=Path)
    pair_cmd.add_argument('pc_ip')
    serve_cmd=sub.add_parser('serve')
    serve_cmd.add_argument('config',type=Path)
    serve_cmd.add_argument('--device',help='Restrict responses to this board IP')
    args=parser.parse_args()
    if args.cmd=='pair':
        print(pair(args.folder,args.pc_ip))
    else:
        try:
            serve(args.config,args.device)
        except KeyboardInterrupt:
            print('Stopped.')
