"""Exercise original saved iframe navigation/resize during real root refreshes."""
from pathlib import Path
import argparse,functools,http.server,json,subprocess,threading,time
from collections import Counter
from urllib.parse import urlsplit

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('name')
parser.add_argument('--runtime',type=Path,default=Path('runtime/ie9-private-diagnostics-36'))
parser.add_argument('--cycles',type=int,default=200)
parser.add_argument('--pending-cancel',action='store_true',help='Also refresh while a child HTTP response is deliberately incomplete')
args=parser.parse_args()
if Path(args.name).name!=args.name or not 1<=args.cycles<=500:parser.error('Use a fresh name and 1-500 cycles')
out=root/'reports/ie9-stability'/args.name;out.mkdir(exist_ok=False)
htdocs=root/'reports/ie9-stability/twn-local';original=(htdocs/'index.html').read_text()
hook='''frame.style.height = height + "px";
window.reproCount=(window.reproCount||0)+1;
if(window.reproCount<4){setTimeout(function(){navigatePage(window.reproCount%2?'ienative/ienative.php':'home.html');},20);}
'''
assert original.count('frame.style.height = height + "px";')==1
original=original.replace('frame.style.height = height + "px";',hook)
counts=Counter();lock=threading.Lock();slow_targets=False
class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map={**http.server.SimpleHTTPRequestHandler.extensions_map,'.php':'text/html'}
    def handle(self):
        try:super().handle()
        except (ConnectionResetError,BrokenPipeError,ConnectionAbortedError):pass
    def end_headers(self):
        self.send_header('X-UA-Compatible','IE=9')
        if urlsplit(self.path).path.endswith(('.html','.php')):self.send_header('Cache-Control','no-store')
        super().end_headers()
    def log_message(self,fmt,*items):
        with lock,(out/'http.txt').open('a') as log:log.write((fmt%items)+'\n')
    def do_GET(self):
        path=urlsplit(self.path).path
        with lock:counts[path]+=1;sequence=counts[path]
        if path in ('/page-a.html','/page-b.html','/page-c.html','/page-d.html'):
            page=path[6].upper()
            markers='<p>LOCAL_PAGE_MARKER_9_8112 PAGE_'+page+'</p><p>LOAD_SEQUENCE_'+str(sequence)+'</p><p id="probe">SCRIPT_PENDING</p><script>document.getElementById("probe").innerText="SCRIPT_MARKER_"+"PASSED: "+(6*7);</script>'
            body=original.replace('</body>',markers+'</body>').encode()
            self.send_response(200);self.send_header('Content-Type','text/html; charset=utf-8');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body);return
        if path=='/ienative/ienative.php':
            body=(htdocs/'ienative/ienative.php').read_bytes()
            self.send_response(200);self.send_header('Content-Type','text/html');self.send_header('Content-Length',str(len(body)));self.end_headers()
            middle=len(body)//2;self.wfile.write(body[:middle]);self.wfile.flush();time.sleep(.2 if slow_targets else .015)
            try:self.wfile.write(body[middle:]);self.wfile.flush()
            except (ConnectionResetError,BrokenPipeError,ConnectionAbortedError):
                with lock:counts['cancelled-target-responses']+=1
            return
        super().do_GET()
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Handler,directory=str(htdocs)))
thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start();rows=[]
try:
    for scenario in ('refresh','tabs'):
        report=out/(scenario+'.txt')
        command=[str(root/'build-recovery-20261129/bin/IEFunctionalTest.exe'),str((root/args.runtime/'iexplore.exe').resolve()),str(report),'http://127.0.0.1:'+str(server.server_port),scenario,str(out/'unused.bin'),str(args.cycles)]
        p=subprocess.run(command,capture_output=True,timeout=240)
        (out/(scenario+'.console.txt')).write_bytes(p.stdout+p.stderr)
        row=json.loads(Path(str(report)+'.result.json').read_text());row.update(scenario=scenario,exit_code=p.returncode);rows.append(row);print(json.dumps(row),flush=True)
    if args.pending_cancel:
        slow_targets=True;report=out/'pending-cancel.txt'
        command=[str(root/'build-recovery-20261129/bin/IENormalTest.exe'),str((root/args.runtime/'iexplore.exe').resolve()),str(report),'--assert-local-page','--wait-ms=2000','--refresh-count=100','--refresh-delay=75','--url=http://127.0.0.1:'+str(server.server_port)+'/page-a.html']
        p=subprocess.run(command,capture_output=True,timeout=90)
        (out/'pending-cancel.console.txt').write_bytes(p.stdout+p.stderr)
        row=json.loads(Path(str(report)+'.result.json').read_text());row.update(scenario='pending-cancel',exit_code=p.returncode);rows.append(row);print(json.dumps(row),flush=True)
finally:
    server.shutdown();server.server_close();thread.join()
    (out/'summary.json').write_text(json.dumps({'results':rows,'requests':dict(counts),'cycles':args.cycles},indent=2))
assert counts['/page-a.html']>=args.cycles+1 and counts['/ienative/ienative.php']>=args.cycles//2,counts
if args.pending_cancel:assert counts['cancelled-target-responses']>0,counts
raise SystemExit(0 if len(rows)==(3 if args.pending_cancel else 2) and all(r['verification_passed'] and r['exit_code']==0 for r in rows) else 1)
