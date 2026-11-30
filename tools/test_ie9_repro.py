"""Replay the user's Home -> IENative iframe sequence from a saved local copy."""
from pathlib import Path
import argparse
import functools
import http.server
import json
import shutil
import subprocess
import threading

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('name')
parser.add_argument('--runtime',type=Path,default=Path('runtime/ie9-private-stability-01'))
parser.add_argument('--cycles',type=int,default=200)
args=parser.parse_args()
if Path(args.name).name!=args.name or not 1<=args.cycles<=1000:parser.error('Use a fresh directory name and 1-1000 cycles')
out=root/'reports/ie9-stability'/args.name
out.mkdir(exist_ok=False)
htdocs=out/'htdocs';shutil.copytree(root/'reports/ie9-stability/twn-local',htdocs)
html=(htdocs/'index.html').read_text()
hook='''frame.style.height = height + "px";
            window.reproCount=(window.reproCount||0)+1;
            if(window.reproCount<LIMIT){setTimeout(function(){navigatePage(window.reproCount%2?'ienative/ienative.php':'home.html');},40);}
            else {var result=document.createElement('p');result.innerText='LOCAL_PAGE_MARKER_9_8112 SCRIPT_MARKER_'+'PASSED: '+(6*7)+' IFRAME_NAVIGATIONS='+window.reproCount;document.body.appendChild(result);}
'''.replace('LIMIT',str(args.cycles))
assert 'frame.style.height = height + "px";' in html
html=html.replace('frame.style.height = height + "px";',hook)
(htdocs/'loop.html').write_text(html)
class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map={**http.server.SimpleHTTPRequestHandler.extensions_map,'.php':'text/html'}
    def handle(self):
        try:super().handle()
        except (ConnectionResetError,BrokenPipeError,ConnectionAbortedError):pass
    def end_headers(self):
        self.send_header('X-UA-Compatible','IE=9')
        super().end_headers()
    def log_message(self,format,*args):
        with (out/'http.txt').open('a') as log:log.write((format%args)+'\n')
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Handler,directory=str(htdocs)))
thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
try:
    report=out/'normal.txt'
    command=[str(root/'build-recovery-20261129/bin/IENormalTest.exe'),str((root/args.runtime/'iexplore.exe').resolve()),str(report),'--assert-local-page','--wait-ms=30000','--url=http://127.0.0.1:'+str(server.server_port)+'/loop.html']
    completed=subprocess.run(command,capture_output=True,timeout=50)
    (out/'console.txt').write_bytes(completed.stdout+completed.stderr)
    result=json.loads(Path(str(report)+'.result.json').read_text())
    result.update(cycles=args.cycles,exit_code=completed.returncode,source='http://twn.moe/ -> IENative (saved local copy)')
    (out/'summary.json').write_text(json.dumps(result,indent=2));print(json.dumps(result))
finally:server.shutdown();server.server_close();thread.join()
raise SystemExit(completed.returncode)
