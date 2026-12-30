"""Local pairing and protocol tests. No listener or external connection."""
import hashlib
import hmac
import json
from pathlib import Path
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import cube_pc as pc

(ROOT/'.cache/tmp').mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(dir=ROOT/'.cache') as directory:
    cfg=pc.config_file(directory)
    cfg.parent.mkdir()
    cfg.write_text('{"city":"Square"}', encoding='utf-8')
    assert pc.pair(directory,'192.168.2.3')==cfg
    settings=json.loads(cfg.read_text(encoding='utf-8'))
    key=bytes.fromhex(settings['pc_key'])
    assert len(key)==32 and settings['city']=='Square'
    try:
        pc.pair(directory,'192.168.2.4')
    except ValueError:
        pass
    else:
        raise AssertionError('Existing key replaced')
    nonce=bytes(range(16))
    request=nonce+hmac.new(key,nonce,hashlib.sha256).digest()
    assert pc.valid_request(request,key)
    report={'cpu':43,'mem':61}
    response=pc.answer(request,key,report)
    assert len(response)<480 and response[:16]==nonce
    assert hmac.compare_digest(response[-32:],hmac.digest(key,response[:-32],'sha256'))
    assert json.loads(response[16:-32])==report
    for malformed in (b'',request[1:],request+b'x',bytes(48)):
        assert pc.answer(malformed,key,report) is None
    for ip in ('127.0.0.1','8.8.8.8','0.0.0.0','name','172.32.0.1'):
        try:
            pc.private_ip(ip)
        except ValueError:
            continue
        raise AssertionError('Non-private address accepted')
    assert pc.cpu_percent((100,200),(125,300))==75
    assert pc.cpu_ticks()[1]>0
print('PASS: paired configuration, LAN restrictions, signed telemetry, malformed requests, Windows CPU API')
