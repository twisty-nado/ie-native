"""Non-destructive recovery checks using a separate build and private copies.

Run after configuring/building build-recovery-20261129. Existing runtime and
report files are never replaced. No debugger, registry changes or remote pages.
"""
from pathlib import Path
import functools
import hashlib
import http.server
import json
import shutil
import subprocess
import sys
import threading

from pe_audit import PE

root = Path(__file__).resolve().parents[1]
binary = root / 'build-recovery-20261129/bin'
reports = root / 'reports/recovery-20261129'
reports.mkdir(exist_ok=False)
results = {'runtime_tested_on_vista': False, 'binaries': [], 'checks': []}

for path in sorted(binary.iterdir()):
    if path.suffix.lower() not in ('.dll', '.exe'):
        continue
    pe = PE(path)
    optional = pe.dirs - 96
    os_version = [pe.u16(optional + 40), pe.u16(optional + 42)]
    subsystem = [pe.u16(optional + 48), pe.u16(optional + 50)]
    results['binaries'].append({
        'file': path.name, 'sha256': hashlib.sha256(pe.data).hexdigest(),
        'machine': hex(pe.machine), 'os_version': os_version,
        'subsystem_version': subsystem, 'imports': pe.imports(),
        'headers_passed': pe.machine == 0x14c and os_version <= [6, 0]
                          and subsystem <= [6, 0],
    })

def run(name, arguments):
    completed = subprocess.run([str(a) for a in arguments], cwd=root,
                               capture_output=True, timeout=60,
                               creationflags=subprocess.CREATE_NO_WINDOW)
    (reports / (name + '.console.txt')).write_bytes(completed.stdout + completed.stderr)
    row = {'name': name, 'exit_code': completed.returncode}
    result = reports / (name + '.txt.result.json')
    if result.exists():
        row.update(json.loads(result.read_text()))
    results['checks'].append(row)
    print(name, json.dumps(row), flush=True)

class LocalHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, fmt, *args):
        with (reports / 'loopback-server.txt').open('a') as log:
            log.write(fmt % args + '\n')

handler = functools.partial(LocalHandler, directory=str(root / 'tests'))
server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), handler)
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
try:
    for version in (6, 7):
        source = root / f'runtime/ie{version}-private'
        target = root / f'runtime/ie{version}-private-recovery-20261129'
        if target.exists():
            raise RuntimeError(f'Refusing to replace {target}')
        shutil.copytree(source, target)
        shims = {'ole6x': 'ole6x', 'u6er32': 'u6er32', 'i6shell': 'i6shell',
                 f'i{version}shim': f'i{version}shimx'}
        if version == 6:
            shims['ie6diagnostics'] = 'ie6diagnostics'
        else:
            shims.update(k7rnel32='k7rnel32', u7theme='u7theme')
        for src, dest in shims.items():
            shutil.copy2(binary / (src + '.dll'), target / (dest + '.dll'))
        page = 'native-page.html' if version == 6 else 'native-page-ie7.html'
        name = f'ie{version}-local'
        run(name, [binary / 'IENormalTest.exe', target / 'iexplore.exe',
                   reports / (name + '.txt'), '--assert-local-page',
                   f'--url=http://127.0.0.1:{server.server_port}/{page}'])
    name = 'ie6-frame-refresh-50'
    run(name, [binary / 'IENormalTest.exe',
               root / 'runtime/ie6-private-recovery-20261129/iexplore.exe',
               reports / (name + '.txt'), '--refresh-count=50',
               '--refresh-delay=350',
               f'--url=http://127.0.0.1:{server.server_port}/refresh-frames.html'])
    run('crash-capture-self-test', [binary / 'IE6CrashCaptureTest.exe',
                                    binary / 'ie6diagnostics.dll'])
    results['synthetic_dumps'] = [str(p.relative_to(root)) for p in
                                 (binary / 'diagnostics').glob('*.dmp')]
finally:
    server.shutdown()
    server.server_close()
    thread.join()
    (reports / 'summary.json').write_text(json.dumps(results, indent=2))

passed = (all(row['headers_passed'] for row in results['binaries'])
          and all(row['exit_code'] == 0 for row in results['checks'])
          and bool(results.get('synthetic_dumps')))
print('All recovery checks passed:', passed)
sys.exit(0 if passed else 1)
