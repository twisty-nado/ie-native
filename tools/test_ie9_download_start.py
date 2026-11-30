"""Reproduce ordinary ZIP downloads without Content-Disposition, as on twn.moe."""
from pathlib import Path
import argparse, functools, hashlib, http.server, io, json, shutil, subprocess, sys, threading, zipfile

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('name');parser.add_argument('runtime',nargs='?')
parser.add_argument('--trace',action='store_true');parser.add_argument('--save',action='store_true')
parser.add_argument('--visible',action='store_true');parser.add_argument('--harness',type=Path)
parser.add_argument('--fixture',type=Path);parser.add_argument('--download-url')
parser.add_argument('--kinds',nargs='+',default=['binary-attachment','zip-inline','zip-attachment','binary-inline'])
args=parser.parse_args()
if args.download_url and (not args.save or not args.fixture or args.kinds!=['zip-inline'] or not args.download_url.startswith(('http://','https://'))):
    parser.error('Remote confirmation requires --save --fixture and --kinds zip-inline with an HTTP(S) URL')
if Path(args.name).name!=args.name or args.name in ('.','..'):parser.error('Use a fresh directory name')
out=root/'reports/ie9-functional'/args.name;out.mkdir(parents=True,exist_ok=False)
package=root/'dist/IENative-Wizard-IE9-Test-20261130-r39'
runtime=root/args.runtime if args.runtime else package/'runtime/ie9-private'
harness=root/args.harness if args.harness else package/'IE9DownloadTest.exe'
archive=io.BytesIO()
with zipfile.ZipFile(archive,'w',zipfile.ZIP_STORED) as z:
    entry=zipfile.ZipInfo('local-inert-data.txt',date_time=(2000,1,1,0,0,0))
    z.writestr(entry, b'Local inert download test.\r\n'*4096)
zipdata=archive.getvalue()
rows=[]
for kind in args.kinds:
    folder=out/kind;folder.mkdir()
    iszip=kind.startswith('zip')
    attachment=kind.endswith('attachment')
    endpoint='/ienative/dist/fixture.'+('zip' if iszip else 'bin')
    payload=(root/args.fixture).read_bytes() if args.fixture else zipdata if iszip else bytes((i*31+17)%256 for i in range(65536))
    link=args.download_url or endpoint
    (folder/'expected-fixture.bin').write_bytes(payload)
    counts={}
    class Handler(http.server.BaseHTTPRequestHandler):
        def handle(self):
            try:super().handle()
            except (ConnectionResetError,BrokenPipeError,ConnectionAbortedError):pass
        def log_message(self,fmt,*args):
            with (folder/'http.txt').open('a') as log:log.write((fmt%args)+'\n')
        def do_GET(self):
            path=self.path.split('?',1)[0];counts[path]=counts.get(path,0)+1
            extra={}
            if path==endpoint:
                data=payload;mime='application/zip' if iszip else 'application/octet-stream'
                if attachment:extra['Content-Disposition']='attachment; filename="local-fixture.'+('zip' if iszip else 'bin')+'"'
            elif path in ('/page-a.html','/page-b.html'):
                data=(root/'tests/ie9-functional.html').read_text().replace('@PAGE@','A' if path.endswith('a.html') else 'B').replace('@SEQUENCE@',str(counts[path]))
                data=data.replace('id="slow-download" href="/download/slow.bin"','id="slow-download" target="_top" href="'+link+'"').encode()
                data=data.replace(b'id="download" href="/download/payload.bin"',('id="download" target="_top" href="'+link+'"').encode())
                mime='text/html; charset=utf-8'
            else:data=b'<html><body>Local fixture</body></html>';mime='text/html'
            self.send_response(200);self.send_header('Content-Type',mime);self.send_header('Content-Length',str(len(data)));self.send_header('Cache-Control','no-store')
            for key,value in extra.items():self.send_header(key,value)
            self.end_headers()
            try:self.wfile.write(data)
            except (ConnectionResetError,BrokenPipeError,ConnectionAbortedError):pass
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
    thread=threading.Thread(target=server.serve_forever);thread.start()
    try:
        report=folder/'cancel.txt'
        saved=folder/'saved-fixture.bin'
        command=[str(harness),str(runtime/'iexplore.exe'),str(report),f'http://127.0.0.1:{server.server_port}','download-save' if args.save else 'download-cancel',str(saved),'10']
        if args.save:command.append('--expected-fixture='+str(folder/'expected-fixture.bin'))
        if args.visible:command.append('--visible')
        run=subprocess.run(command,capture_output=True,timeout=90,creationflags=subprocess.CREATE_NO_WINDOW)
        (folder/'console.txt').write_bytes(run.stdout+run.stderr)
        result=json.loads(Path(str(report)+'.result.json').read_text())
        result.update(kind=kind,exit_code=run.returncode,download_requested=counts.get(endpoint,0),payload_sha256=hashlib.sha256(payload).hexdigest())
        if args.download_url:result['remote_download_url']=args.download_url
        if args.save:result['saved_bytes_match']=saved.exists() and saved.read_bytes()==payload
        trace=runtime/'ie9-registry-trace.txt'
        if trace.exists():shutil.copy2(trace,folder/'registry-trace.txt')
        rows.append(result);print(json.dumps(result),flush=True)
        if iszip and args.trace:
            traced=subprocess.run([str(root/'build-recovery-20261129/bin/IEProbe.exe'),str(runtime/'iexplore.exe'),str(folder/'trace.txt'),f'--url=http://127.0.0.1:{server.server_port}/page-a.html','--download-trace','--click-download=slow-download'],capture_output=True,timeout=60,creationflags=subprocess.CREATE_NO_WINDOW)
            (folder/'trace-console.txt').write_bytes(traced.stdout+traced.stderr)
    finally:server.shutdown();server.server_close();thread.join();(folder/'request-counts.json').write_text(json.dumps(counts,indent=2))
(out/'summary.json').write_text(json.dumps(rows,indent=2))
raise SystemExit(0 if rows and all(row['verification_passed'] and row.get('saved_bytes_match',True) for row in rows) else 1)
