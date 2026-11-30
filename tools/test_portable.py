"""Development-host QA of the exact portable folder using its native server."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess
import time
import urllib.error
import urllib.request

root = Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--name',default='IENative-Vista-Test-20261129')
parser.add_argument('--report',default='vista-portable-qa-20261129')
args=parser.parse_args()
if any(Path(name).name!=name or name in ('.','..') for name in (args.name,args.report)):
    parser.error('names must be individual directory names')
release = root / 'dist' / args.name
out = root / 'reports' / args.report
out.mkdir(exist_ok=False)
rows = []
log = (out / 'native-server.txt').open('wb')
server = subprocess.Popen([str(release / 'IELocalServer.exe'), str(release / 'tests'), '0'],
                          stdout=log, stderr=subprocess.STDOUT,
                          creationflags=subprocess.CREATE_NO_WINDOW)
try:
    base = None
    for _ in range(100):
        text = (out / 'native-server.txt').read_text(errors='replace')
        match = re.search(r'LOCAL_TEST_URL=(http://127\.0\.0\.1:\d+)', text)
        if match:
            base = match[1]
            break
        if server.poll() is not None:
            raise RuntimeError('Native fixture server exited')
        time.sleep(.05)
    assert base, 'Native fixture server did not start'
    payload = bytes((i*31+17) % 256 for i in range(65536))
    assert urllib.request.urlopen(base+'/download/payload.bin', timeout=5).read() == payload
    assert b'PAGE_A' in urllib.request.urlopen(base+'/page-a.html', timeout=5).read()
    assert b'@PAGE@' not in urllib.request.urlopen(base+'/page-a.html', timeout=5).read()
    try:
        urllib.request.urlopen(base+'/missing', timeout=5)
        raise AssertionError('Missing fixture must return HTTP 404')
    except urllib.error.HTTPError as error:
        assert error.code == 404 and b'PAGE_MISSING' in error.read()
    print('Portable native server: pages/download bytes/404 passed', flush=True)

    def run(name, arguments):
        completed = subprocess.run([str(a) for a in arguments], capture_output=True,
                                   timeout=240, creationflags=subprocess.CREATE_NO_WINDOW)
        (out / (name + '.console.txt')).write_bytes(completed.stdout + completed.stderr)
        report = out / (name + '.txt')
        result = json.loads(Path(str(report) + '.result.json').read_text())
        result.update(name=name, exit_code=completed.returncode)
        rows.append(result)
        print(json.dumps(result), flush=True)

    versions=(6,7,8,9) if (release/'runtime/ie9-private/iexplore.exe').exists() else (6,7,8)
    for version in versions:
        name = f'ie{version}-page'
        fixture = 'native-page.html' if version == 6 else f'native-page-ie{version}.html'
        run(name, [release / 'IENormalTest.exe', release / f'runtime/ie{version}-private/iexplore.exe',
                   out / (name + '.txt'), '--assert-local-page', '--url='+base+'/'+fixture])
        name = f'ie{version}-launcher'
        command = [release / 'IENormalTest.exe', release / 'IENative.exe',
                   out / (name + '.txt'), f'--launcher={version}']
        if version in (7,8):
            command.append('--ui-checks')
        run(name, command)
    for scenario in ('navigation', 'tabs', 'refresh', 'download-cancel'):
        name = 'ie8-' + scenario
        run(name, [release / 'IEFunctionalTest.exe', release / 'runtime/ie8-private/iexplore.exe',
                   out / (name + '.txt'), base, scenario, out / 'cancelled.bin', '200'])
    if 9 in versions:
        with (out/'native-server-ie9.txt').open('wb') as log9:
            server9=subprocess.Popen([str(release/'IELocalServer.exe'),str(release/'tests'),'0','9'],stdout=log9,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
            try:
                base9=None
                for _ in range(100):
                    text=(out/'native-server-ie9.txt').read_text(errors='replace')
                    match=re.search(r'LOCAL_TEST_URL=(http://127\.0\.0\.1:\d+)',text)
                    if match:base9=match[1];break
                    if server9.poll() is not None:raise RuntimeError('IE9 native fixture server exited')
                    time.sleep(.05)
                assert base9
                fixture9=urllib.request.urlopen(base9+'/page-a.html',timeout=5).read()
                assert b'content="IE=9"' in fixture9 and b'LOCAL_PAGE_MARKER_9_8112' in fixture9 and b'@PAGE@' not in fixture9
                for scenario in ('navigation','tabs','refresh'):
                    name='ie9-'+scenario
                    run(name,[release/'IEFunctionalTest.exe',release/'runtime/ie9-private/iexplore.exe',out/(name+'.txt'),base9,scenario,out/'ie9-unused.bin','100'])
                    loaded=[Path(line[7:]) for line in (out/(name+'.txt')).read_text().splitlines() if line.startswith('MODULE ')]
                    runtime=(release/'runtime/ie9-private').resolve()
                    rows[-1]['private_ie9_core_only']=all(len([p for p in loaded if p.name.lower()==dll])==1 and all(p.resolve().parent==runtime for p in loaded if p.name.lower()==dll) for dll in ('ieframe.dll','mshtml.dll','jscript9.dll','i9rtutil.dll','u9lmon.dll','w9ninet.dll'))
            finally:
                server9.terminate();server9.wait(timeout=5)
finally:
    server.terminate()
    server.wait(timeout=5)
    log.close()
    (out / 'summary.json').write_text(json.dumps(rows, indent=2))
manifest = json.loads((release / 'package-manifest.json').read_text())
for entry in manifest['files']:
    path = release / entry['file']
    assert hashlib.sha256(path.read_bytes()).hexdigest() == entry['sha256'], path
print('Packaged files still match their manifest', flush=True)
raise SystemExit(0 if all(r['verification_passed'] and r['exit_code'] == 0 and r.get('private_ie9_core_only',True) for r in rows) else 1)
