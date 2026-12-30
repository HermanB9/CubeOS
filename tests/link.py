"""Offline integration tests. No SSH, shortcuts, hardware or persistent settings."""
import hmac
import http.client
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
import cube_link as l
import linux_probe
import cube_job

key = bytes(range(32))
calls=[]
bridge=l.Bridge(key, lambda code,apps: calls.append(code) or True)
def packet(raw):
    return raw+hmac.digest(key,raw,'sha256')
cfg=l.validate(dict(keys=[3]+[0]*8))
def send(now, action=b'', config=cfg):
    nonce = os.urandom(16)
    answer = bridge.reply(packet(nonce+action),'192.168.1.20',dict(state=1,remote=0),config,now)
    assert answer[:16]==nonce and packet(answer[:-32])==answer and len(answer)<960
    return json.loads(answer[16:-32])
assert bridge.reply(bytes(48),'a',{},cfg,0) is None
one=b'\1'+send(1)['ticket'].encode()
assert send(2,one)['ack']==1 and send(3,one)['ack']==0
assert send(12,b'\1'+send(4)['ticket'].encode())['ack']==0
assert send(14,b'\1'+send(13)['ticket'].encode(),l.DEFAULT)['ack']==0
assert calls==[3]
print('PASS signed telemetry, expiry, config changes, replay, no real key presses')
(ROOT/'.cache/tmp').mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(dir=ROOT/'.cache') as folder:
    base=Path(folder)
    for code in (0,7):
        cmd=[sys.executable,'-I','-B','-c','import sys;sys.stdin.readline();sys.exit(%d)'%code]
        with subprocess.Popen(cmd, stdin=subprocess.PIPE) as child:
            tracker=l.Tracker()
            assert tracker.update(l.local_matches('pid',str(child.pid)),True)==1
            child.communicate(b'\n',timeout=5)
            assert tracker.update([],True)==(3 if code else 2)
        path=base/'result.json'
        assert cube_job.run([sys.executable,'-I','-B','-c','exit(%d)'%code],path)==code
        assert linux_probe.find('record','',base,path)==(3 if code else 2)
    print('PASS Windows process handle and recorded success/error')
    childcode = "import socket,sys;s=socket.socket();s.bind(('127.0.0.1',0));s.listen();print(s.getsockname()[1],flush=True);sys.stdin.readline()"
    demo = base/'cubeos_test_listener.py'
    demo.write_text(childcode)
    with subprocess.Popen([sys.executable,'-I','-B',str(demo)],stdin=subprocess.PIPE,stdout=subprocess.PIPE) as child:
        try:
            port = child.stdout.readline().decode().strip()
            assert l.local_matches('port',port)[0][0]==child.pid
            assert l.local_matches('name',demo.name)[0][0]==child.pid
        finally:
            child.communicate(b'\n',timeout=5)
    print('PASS Windows listening port and script name')
    tr=l.Tracker()
    assert tr.update(['123:400'])==1 and tr.update(5)==5 and tr.update([])==4
    assert tr.update(6)==6 and tr.update([])==0
    with patch.object(linux_probe.os,'getuid',return_value=0,create=True):
        p=base/'123'
        p.mkdir()
        (p/'stat').write_text('123 (name) S '+'0 '*18+'400')
        (p/'comm').write_text('python')
        (p/'cmdline').write_bytes(b'python\0/home/demo/train.py\0')
        assert linux_probe.find('name','train.py',base)==['123:400']
        assert linux_probe.find('pid','123',base)==['123:400']
        assert linux_probe.find('name','rain.py',base)==[]
        (base/'net').mkdir()
        (base/'net'/'tcp').write_text('header\n 1: 00000000:1F90 0:0 0A 0 0 0 0 0 812')
        (p/'fd').mkdir()
        (p/'fd'/'3').touch()
        with patch.object(linux_probe.os,'readlink',return_value='socket:[812]'):
            assert linux_probe.find('port','8080',base)==['123:400']
    print('PASS Linux /proc fixtures by PID, script, TCP; disconnect, ambiguous match, unknown outcome')
    csv=base/'frames.csv'
    csv.write_text('Application,MsBetweenPresents\n'+'game.exe,10\n'*99+'game.exe,20\nother.exe,50\n')
    assert l.frametimes(csv,'game.exe')==dict(fps=99,low=50)
    assert not l.frametimes(csv,'absent')
    link=l.Link(base)
    link.save(dict(source='ssh',mode='pid',target='123',host='192.168.1.12',user='example',
                   fingerprint='SHA256:'+'A'*43,password='TEST-ONLY'))
    assert 'TEST-ONLY' not in link.settings.read_text() and 'TEST-ONLY' not in json.dumps(link.snapshot())
    assert not l.Link(base).ready
    with patch.object(l,'addresses',return_value=['192.168.1.2']):
        link.pair('192.168.1.2')
        raw=l.pc.config_file(base).read_bytes()
        link.pair('192.168.1.2')
        assert l.pc.config_file(base).read_bytes()==raw
    with l.studio(link,0) as server:
        threading.Thread(target=server.serve_forever,daemon=True).start()
        def req(method,path,headers={}):
            c=http.client.HTTPConnection('127.0.0.1',server.server_port,timeout=5)
            c.request(method,path,'{}',headers)
            resp=c.getresponse()
            body=resp.read()
            c.close()
            return resp.status,body
        assert link.csrf.encode() in req('GET','/')[1]
        assert req('GET','/api',{'Host':'invalid'})[0]==403
        assert req('POST','/save')[0]==403
        assert req('POST','/save',{'X-Cube':link.csrf})[0]==200
        assert link.password==''
        server.shutdown()
    print('PASS frame timing, pairing, password redaction, loopback Studio, POST checks')
    link.save(dict(mode='pid', target=str(os.getppid())))
    workers=[threading.Thread(target=job,daemon=True) for job in (link.computer,link.monitor)]
    for t in workers:
        t.start()
    for _ in range(60):
        time.sleep(.1)
        if 'mem' in link.report() and link.report()['state']==1:
            break
    link.stop.set()
    for t in workers:
        t.join(5)
    assert 'mem' in link.report() and link.report()['state']==1,link.report()
    print('PASS live read-only local sensors, PID, worker shutdown')
