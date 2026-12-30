"""Offline Studio, Linux agent and TLS MQTT integration tests. Uses a temporary test CA."""
import datetime
import hashlib
import hmac
import http.client
import json
from pathlib import Path
import socket
import ssl
import struct
import sys
import tempfile
import threading
import time
from unittest.mock import patch

from cryptography import x509
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.x509.oid import NameOID

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import cube_cloud as cloud
import cube_link
import cube_server


def tls(tmp):
    key = rsa.generate_private_key(public_exponent=65537,key_size=2048)
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'localhost')])
    now = datetime.datetime.now(datetime.timezone.utc)
    cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key())
        .serial_number(123).not_valid_before(now-datetime.timedelta(hours=1))
        .not_valid_after(now+datetime.timedelta(days=1))
        .add_extension(x509.SubjectAlternativeName([x509.DNSName('localhost')]),False)
        .sign(key,hashes.SHA256()))
    pem = tmp/'test.pem'
    pem.write_bytes(cert.public_bytes(serialization.Encoding.PEM))
    priv = tmp/'test.key'
    priv.write_bytes(key.private_bytes(serialization.Encoding.PEM,
                     serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(pem,priv)
    return ctx,ssl.create_default_context(cafile=str(pem))


def mqtt_read(sock):
    def read(n):
        data=b''
        while len(data)<n:
            part=sock.recv(n-len(data))
            assert part
            data+=part
        return data
    k=read(1)[0]
    size=0
    for i in range(4):
        b=read(1)[0]
        size|=(b&127)<<(7*i)
        if not b&128:
            return k,read(size)
    raise AssertionError()


def studio(tmp,port):
    link = cube_link.Link(tmp)
    data = dict(enabled=True,pc=True,servers=3,host='localhost',port=port,user='publisher',
                password='WRITER-TEST',reader='board',readpass='READER-TEST')
    with cube_link.studio(link,0) as web:
        threading.Thread(target=web.serve_forever,daemon=True).start()
        def post(d,key=link.csrf):
            c=http.client.HTTPConnection('127.0.0.1',web.server_port,timeout=4)
            c.request('POST','/cloud',json.dumps(d),{'X-Cube':key})
            res=c.getresponse()
            res.read()
            c.close()
            return res.status
        assert post(data,'wrong')==403
        assert post(dict(data,host='mqtt://example'))==400
        assert post(dict(data,servers=4))==400
        assert post(data)==200
        path=tmp/'CubeOS/cloud.json'
        raw=path.read_bytes()
        assert len(raw)<2048 and b'WRITER-TEST' not in raw
        card=json.loads(raw)
        assert card['user']=='board' and card['password']=='READER-TEST'
        assert set(card['keys'])==set(cloud.SOURCES) and len(set(card['keys'].values()))==4
        assert post(dict(data,password='',readpass=''))==200 and path.read_bytes()==raw
        assert post(dict(data,host='other.example',password=''))==400
        assert post(dict(data,reader='new',readpass=''))==400
        for i in range(1,4):
            p=json.loads((tmp/f'gpu{i}.json').read_bytes())
            assert p==cloud.publisher(link.cloud,'gpu'+str(i))
            assert p['key']==card['keys'][p['source']] and 'READER-TEST' not in str(p)
        snap=json.dumps(cube_link.Link(tmp).snapshot())
        for secret in ['WRITER-TEST','READER-TEST',*card['keys'].values()]:
            assert secret not in snap
        assert post(dict(enabled=False))==200 and not link.cloud['enabled']
        assert post(dict(data,pc=False))==200 and 'pc' not in json.loads(path.read_bytes())['keys']
        assert post(data)==200
        web.shutdown()
    return link


def publish(tmp):
    server,client=tls(tmp)
    with socket.socket() as broker:
        broker.bind(('127.0.0.1',0))
        broker.listen()
        broker.settimeout(10)
        link=studio(tmp,broker.getsockname()[1])
        cfg=cloud.publisher(link.cloud,'pc')
        assert client.verify_mode==ssl.CERT_REQUIRED and client.check_hostname
        report=dict(state=1,remote=0,cpu=11,gpu=99,mem=28,jg=97,jm=1234,js=8000,jt=60,
                    ticket='forbidden',keys=[1],host='private-server',password='private',target='train.py')
        link.report=lambda: report
        with patch.object(cloud.ssl,'create_default_context',return_value=client):
            worker=threading.Thread(target=link.publish,daemon=True)
            worker.start()
            for n in range(2):
                tcp,_=broker.accept()
                tcp.settimeout(5)
                with server.wrap_socket(tcp,server_side=True) as sock:
                    kind,hello=mqtt_read(sock)
                    assert kind==16 and hello.startswith(b'\x00\x04MQTT\x04\xc2')
                    assert hello.endswith(cloud.field('publisher')+cloud.field('WRITER-TEST'))
                    if n==0:
                        sock.sendall(b'\x20\x02\x00\x05')
                        continue
                    sock.sendall(b'\x20\x02\x00\x00')
                    kind,body=mqtt_read(sock)
                    prefix=cloud.field(cloud.topic(cfg))
                    assert kind==0x32 and body.startswith(prefix)
                    mid=body[len(prefix):len(prefix)+2]
                    frame=body[len(prefix)+2:]
                    stamp=struct.unpack('>Q',frame[:8])[0]
                    assert abs(time.time()-stamp)<4 and len(frame)<768
                    assert json.loads(frame[8:-32])=={k:v for k,v in report.items() if type(v)==int}
                    raw=cloud.topic(cfg).encode()+b'\0'+frame[:-32]
                    assert hmac.digest(bytes.fromhex(cfg['key']),raw,'sha256')==frame[-32:]
                    sock.sendall(b'\x40\x02'+mid)
                    for _ in range(100):
                        if '已上报' in link.cloud_status:
                            break
                        time.sleep(.01)
                    assert '已上报' in link.cloud_status
                    link.stop.set()
                    link.save_cloud(dict(enabled=False))
                    assert mqtt_read(sock)==(224,b'')
                    worker.join(3)
                    assert not worker.is_alive()


(ROOT/'.cache/tmp').mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(dir=ROOT/'.cache/tmp') as d:
    publish(Path(d))
print('PASS Studio pairing, secret isolation, scoped exports, TLS, MQTT auth retry, PUBACK and shutdown')
sampler=cube_server.LinuxReport(dict(mode='pid',target='123',gpu=0))
for match,state in [([],0),(['123:9'],1),([],4),(2,2),(3,3),(5,5),(6,6)]:
    with patch.object(cube_server.linux_probe,'probe',return_value=dict(match=match,values=['88','510','1024','70'])):
        result=sampler()
        assert result['state']==state and result['jg']==88 and result['jt']==70
print('PASS Linux agent states, unknown exits and GPU fields')
