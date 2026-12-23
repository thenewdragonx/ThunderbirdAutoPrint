"""Protocol smoke test on disposable CI runner; never dispatch print jobs."""
import subprocess, struct, json, hashlib, base64, sys
from pathlib import Path
p=subprocess.Popen([str(Path(sys.argv[1]).resolve())],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
def send(o):
    b=json.dumps(o).encode();p.stdin.write(struct.pack('<I',len(b))+b);p.stdin.flush()
    h=p.stdout.read(4);assert len(h)==4,'host closed';n=struct.unpack('<I',h)[0];assert 0<n<262144
    return json.loads(p.stdout.read(n))
try:
    assert send({'op':'inspect'})['ok']
    assert not send({'op':'unknown'})['ok']
    assert not send({'op':'begin','name':'bad.exe','size':1,'hash':'0'*64})['ok']
    b=b'CI protocol test'; h=hashlib.sha256(b).hexdigest()
    for _ in range(2):
        assert send({'op':'begin','name':'test.txt','size':len(b),'hash':h})['ok']
        assert send({'op':'chunk','data':base64.b64encode(b).decode()})['ok']
        assert send({'op':'commit'})['status']=='queued'
    assert sum(j['id']==h+'.txt' for j in send({'op':'inspect'})['jobs'])==1
    assert send({'op':'test-print'})['status']=='queued'
    print('Native protocol smoke test passed; no print dispatched')
finally:
    p.stdin.close();p.wait(timeout=10)
