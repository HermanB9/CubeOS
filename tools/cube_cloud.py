"""CubeOS read-only telemetry. MQTT 3.1.1 over verified TLS, publish-only, QoS 1."""
import hashlib
import hmac
import json
import re
import secrets
import socket
import ssl
import struct
import time

FIELDS = ('cpu gpu mem tcpu tgpu vram total watts fan rx tx read write fps low minutes '
          'state remote jg jm js jt').split()
SOURCES = ('pc', 'gpu1', 'gpu2', 'gpu3')


def check_text(value, limit):
    if not isinstance(value, str) or not 0 < len(value.encode()) <= limit or any(ord(c)<32 for c in value):
        raise ValueError('text')
    return value


def check_endpoint(d):
    host = check_text(d['host'], 127)
    if not all(re.fullmatch(r'[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?', part)
               for part in host.split('.')) or host.split('.')[-1].isdigit():
        raise ValueError('broker DNS name')
    if type(d['port']) is not int or not 1 <= d['port'] <= 65535:
        raise ValueError('port')
    check_text(d['user'], 96)
    check_text(d['password'], 192)
    if not re.fullmatch('[a-f0-9]{24}', d['group']):
        raise ValueError('group')


def pairing(data, previous=None):
    """Generate per-source keys once. Never put LAN keys or SSH settings on a server."""
    old = previous or {}
    endpoint = {k:data[k] for k in ('host','port','user')}
    same = all(endpoint[k]==old.get(k) for k in endpoint)
    endpoint.update(password=data['password'] or (old.get('password') if same else ''),
                    group=old.get('group') or secrets.token_hex(12))
    check_endpoint(endpoint)
    reader = data['reader']
    if reader:
        reuse = same and reader == old.get('reader')
        readpass = data['readpass'] or (old.get('readpass') if reuse else '')
        check_endpoint(dict(endpoint,user=reader,password=readpass))
    else:
        if data['readpass']:
            raise ValueError('reader')
        readpass = ''
    n = data['servers']
    if type(n) is not int or not 0 <= n <= 3 or type(data['pc']) is not bool or not (data['pc'] or n):
        raise ValueError('sources')
    keys = {s:old.get('keys',{}).get(s) or secrets.token_hex(32)
            for s in SOURCES if (data['pc'] if s=='pc' else int(s[-1])<=n)}
    return dict(endpoint,reader=reader,readpass=readpass,keys=keys,pc=data['pc'],servers=n)


def board(cfg):
    return dict(host=cfg['host'],port=cfg['port'],group=cfg['group'],keys=cfg['keys'],
                user=cfg['reader'] or cfg['user'],password=cfg['readpass'] or cfg['password'])


def publisher(cfg, source):
    return dict({k:cfg[k] for k in ('host','port','group','user','password')},
                source=source,key=cfg['keys'][source])


def topic(cfg):
    return 'cubeos/'+cfg['group']+'/'+cfg['source']


def frame(cfg, report):
    # Only numeric samples. No PID, username, filenames, SSH credentials or shortcut tickets.
    sample = {k:report[k] for k in FIELDS if type(report.get(k)) is int}
    if sample.get('state') not in range(7):
        sample['state'] = 5
    body = struct.pack('>Q', int(time.time())) + json.dumps(sample,separators=(',',':')).encode()
    raw = topic(cfg).encode()+b'\0'+body
    return body + hmac.digest(bytes.fromhex(cfg['key']),raw,'sha256')


def field(value):
    b = value.encode()
    return struct.pack('>H',len(b))+b


def send(sock, kind, body):
    packet = bytearray([kind])
    size = len(body)
    while size >= 128:
        packet.append((size & 127) | 128)
        size >>= 7
    sock.sendall(packet+bytes([size])+body)


def ack(sock, kind, expected):
    # Both CONNACK and PUBACK have a fixed two-byte variable header.
    data = bytearray()
    while len(data)<4:
        chunk = sock.recv(4-len(data))
        if not chunk:
            raise ConnectionError('closed')
        data.extend(chunk)
    if data != struct.pack('>BBH',kind,2,expected):
        raise ConnectionError('MQTT acknowledgement rejected')


def run(cfg, report, stop, status, interval=3):
    check_endpoint(cfg)
    if cfg['source'] not in SOURCES or not re.fullmatch('[0-9a-f]{64}',cfg['key']):
        raise ValueError('publisher')
    client = 'cubepub'+secrets.token_hex(8)
    hello = field('MQTT')+b'\x04\xc2\x00\x2d'+field(client)+field(cfg['user'])+field(cfg['password'])
    delay = 2
    while not stop.is_set():
        status('正在连接 MQTT')
        try:
            ctx = ssl.create_default_context()
            ctx.minimum_version = ssl.TLSVersion.TLSv1_2
            with socket.create_connection((cfg['host'],cfg['port']),timeout=8) as tcp:
                with ctx.wrap_socket(tcp,server_hostname=cfg['host']) as sock:
                    send(sock,0x10,hello)
                    ack(sock,0x20,0)
                    mid = 1
                    while not stop.is_set():
                        stats = report()
                        if stop.is_set():
                            break
                        body = field(topic(cfg))+struct.pack('>H',mid)+frame(cfg,stats)
                        send(sock,0x32,body)
                        ack(sock,0x40,mid)
                        status('已上报 · '+time.strftime('%H:%M:%S'))
                        delay = 2
                        mid = mid % 65535 + 1
                        stop.wait(interval)
                    send(sock,0xe0,b'')
        except ssl.SSLError:
            status('TLS 失败，请检查域名、证书和时间')
        except (OSError, TimeoutError) as err:
            status('请检查账户和主题权限' if str(err)=='MQTT acknowledgement rejected' else '网络中断，等待重连')
        if stop.wait(delay):
            break
        delay = min(delay*2,60)
