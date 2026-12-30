"""Check the real SSH client against a disposable in-process test peer."""
import base64
import hashlib
import json
from pathlib import Path
import socket
import sys
import threading
import time
from unittest.mock import patch

import paramiko
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
import cube_link as link

host_key = paramiko.RSAKey.generate(2048)
fingerprint = 'SHA256:'+base64.b64encode(hashlib.sha256(host_key.asbytes()).digest()).decode().rstrip('=')
client_sock, server_sock = socket.socketpair()


class Peer(paramiko.ServerInterface):
    def check_auth_password(self,username,password):
        assert (username,password)==('test','temporary')
        return paramiko.AUTH_SUCCESSFUL

    def check_channel_request(self,kind,chanid):
        return paramiko.OPEN_SUCCEEDED if kind=='session' else paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED

    def check_channel_exec_request(self,channel,command):
        assert command==b'python3 -'
        return True


def serve():
    server = paramiko.Transport(server_sock)
    server.add_server_key(host_key)
    server.start_server(server=Peer())
    try:
        for state in (['4321:987'],[]):
            channel = server.accept(5)
            channel.settimeout(5)
            body = channel.makefile('rb').read().decode()
            options,probe = body.split('\n',1)
            assert options=="OPTIONS = {'mode': 'pid', 'target': '4321', 'gpu': 0}"
            assert probe==Path(link.HERE/'linux_probe.py').read_text('utf-8')
            reply = {'match':state,'values':['95',' 5304',' 8188',' 68']}
            channel.sendall((json.dumps(reply)+'\n').encode())
            for _ in range(200):
                if channel.closed:
                    break
                time.sleep(.005)
            recorded.append(state)
        done.wait(5)
    finally:
        server.close()


original = paramiko.SSHClient.connect
def in_memory(self,*args,**kwargs):
    return original(self,*args,sock=client_sock,**kwargs)


recorded = []
done = threading.Event()
t=threading.Thread(target=serve,daemon=True)
t.start()
config=link.validate(dict(source='ssh',host='127.0.0.1',user='test',mode='pid',target='4321',fingerprint=fingerprint))
remote, tracker = link.Remote(), link.Tracker()
try:
    with patch.object(paramiko.SSHClient,'connect',in_memory):
        for expected in (1,4):
            match,values=remote.sample(config,'temporary')
            assert values==[95,5304,8188,68] and tracker.update(match)==expected
finally:
    for _ in range(100):
        if len(recorded)==2:
            break
        time.sleep(.005)
    if remote.client:
        transport = remote.client.get_transport()
        remote.close()
        if transport:
            transport.join(2)
    done.set()
    t.join(6)
assert len(recorded)==2
print('PASS SSH client, pinned host, reused session, stdin probe, GPU metrics and stopped/unknown state')
