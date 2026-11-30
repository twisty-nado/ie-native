"""Owned per-user installer, transport and updater integration checks."""
from pathlib import Path
import argparse,configparser,hashlib,http.server,json,os,shutil,ssl,subprocess,threading,time,winreg
parser=argparse.ArgumentParser();parser.add_argument('--name',default='installer-r43-qa');parser.add_argument('--smoke',action='store_true');args=parser.parse_args()
if Path(args.name).name!=args.name:parser.error('Use a fresh report directory name')
root=Path(__file__).resolve().parents[1];out=root/'reports'/args.name;out.mkdir(exist_ok=False)
payload=root/'dist/IENative-Vista-Complete-20261130-r43';app=out/'app';rows=[];server=None;thread=None
env=os.environ.copy();env['IE_NATIVE_UPDATER_NO_AUTO']='1'
def run(command,timeout=60):return subprocess.run(list(map(str,command)),cwd=root,env=env,capture_output=True,timeout=timeout,creationflags=subprocess.CREATE_NO_WINDOW)
def record(name,passed,**data):
    rows.append({'case':name,'passed':bool(passed),**data});(out/'summary.json').write_text(json.dumps(rows,indent=2));print(json.dumps(rows[-1]),flush=True);assert passed,name
def hashfile(path):return hashlib.sha256(path.read_bytes()).hexdigest()
try:
    key=r'Software\Microsoft\Windows\CurrentVersion\Uninstall\IENative-Installer-Test_is1'
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER,key):raise RuntimeError('Existing test installer registration; refusing to touch it')
    except FileNotFoundError:pass
    old=app/'versions/r42';old.mkdir(parents=True);shutil.copy2(root/'dist/IENative-Vista-Complete-20261130-r42/IENative.exe',old/'IENative.exe')
    (old/'keep-this-file.txt').write_text('Previous version must remain unchanged.\n');oldhash=hashfile(old/'IENative.exe')
    (app/'installation.ini').write_text('[Install]\nCurrentVersion=r42\n',encoding='ascii')
    installed=run([root/'dist/IENative-Setup-Test-r43.exe','/VERYSILENT','/SUPPRESSMSGBOXES','/SP-','/NORESTART','/NOICONS','/DIR='+str(app),'/LOG='+str(out/'install.log')],180)
    (out/'install-console.txt').write_bytes(installed.stdout+installed.stderr);version=app/'versions/r43'
    record('per-user-installer',installed.returncode==0 and (version/'IENative.exe').exists(),exit_code=installed.returncode)
    manifest=json.loads((payload/'package-manifest.json').read_text())
    record('installed-payload-exact',all(hashfile(version/item['file'])==item['sha256'] for item in manifest['files']),files=len(manifest['files']))
    ini=configparser.ConfigParser();ini.read(app/'installation.ini');record('side-by-side-rollback',ini['Install']['CurrentVersion']=='r43' and ini['Install']['PreviousVersion']=='r42' and hashfile(old/'IENative.exe')==oldhash and (old/'keep-this-file.txt').exists())
    check=run([version/'IENative.exe','--verify-ui']);record('launcher-icon-and-back-paint',check.returncode==0)
    selftest=run([version/'tools/IEUpdater.exe','--self-test']);(out/'updater-self-test.json').write_bytes(selftest.stdout);record('updater-channel-integrity-tests',selftest.returncode==0)
    if args.smoke:raise SystemExit(0)
    state=out/'live-update-state';live=run([version/'tools/IEUpdater.exe','--check-only','--state-dir='+str(state)],90);(out/'updater-live.json').write_bytes(live.stdout)
    record('live-github-no-downgrade',live.returncode==0 and not json.loads(live.stdout)['available'])
    for name,automatic,last in [('disabled',0,0),('daily-limit',1,int((time.time()+11644473600)*10000000))]:
        directory=out/name;directory.mkdir();(directory/'settings.ini').write_text(f'[Updates]\nAutomatic={automatic}\nLastCheck={last}\n',encoding='ascii')
        check=run([version/'tools/IEUpdater.exe','--background','--state-dir='+str(directory)])
        record('automatic-check-'+name,check.returncode==0 and not list(directory.glob('download-*')))
    tls=out/'tls';tls.mkdir();openssl=Path('C:/Program Files/Git/usr/bin/openssl.exe')
    cert=run([openssl,'req','-x509','-newkey','rsa:2048','-nodes','-keyout',tls/'key.pem','-out',tls/'cert.pem','-days','2','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost','-addext','basicConstraints=critical,CA:TRUE']);assert cert.returncode==0
    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self,*args):pass
        def do_GET(self):
            if self.path=='/redirect':self.send_response(302);self.send_header('Location',f'http://localhost:{self.server.server_port}/plain');self.end_headers();return
            self.send_response(200);self.send_header('Content-Length','4');self.end_headers();self.wfile.write(b'safe')
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler);context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.minimum_version=ssl.TLSVersion.TLSv1_2;context.maximum_version=ssl.TLSVersion.TLSv1_2;context.load_cert_chain(tls/'cert.pem',tls/'key.pem');server.socket=context.wrap_socket(server.socket,server_side=True)
    thread=threading.Thread(target=server.serve_forever);thread.start();curl=version/'tools/update-transport/curl.exe'
    common=[curl,'--disable','--silent','--show-error','--fail','--location','--proto','=https','--proto-redir','=https','--tlsv1.2','--tls-max','1.2','--max-time','10','--output',tls/'response.bin']
    rejected=run(common+['--cacert',version/'tools/update-transport/cacert.pem',f'https://localhost:{server.server_port}/'])
    record('untrusted-certificate-rejected',rejected.returncode==60,exit_code=rejected.returncode)
    trusted=run(common+['--cacert',tls/'cert.pem',f'https://localhost:{server.server_port}/'])
    record('tls12-trusted-fixture',trusted.returncode==0 and (tls/'response.bin').read_bytes()==b'safe')
    redirect=run(common+['--cacert',tls/'cert.pem',f'https://localhost:{server.server_port}/redirect'])
    record('https-downgrade-rejected',redirect.returncode!=0,exit_code=redirect.returncode)
    for choice in ['6','7','7-vista','8','9']:
        report=out/f'wizard-{choice}.txt';check=run([version/'build/Release/IENormalTest.exe',version/'IENative.exe',report,'--launcher='+choice],40)
        row=json.loads(Path(str(report)+'.result.json').read_text());record('installed-wizard-'+choice,check.returncode==0 and row['verification_passed'])
finally:
    if server:server.shutdown();server.server_close()
    if thread:thread.join(timeout=10)
    uninstall=app/'uninstall/unins000.exe'
    if uninstall.exists():
        removed=run([uninstall,'/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/LOG='+str(out/'uninstall.log')],120)
        record('test-uninstall-preserves-previous',removed.returncode==0 and (app/'versions/r42/keep-this-file.txt').exists())
