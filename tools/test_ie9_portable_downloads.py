"""Test packaged native download tools and unchanged r37 IE9; host-side Python only."""
from pathlib import Path
import hashlib, json, subprocess, sys, threading

root = Path(__file__).resolve().parents[1]
package = root / (sys.argv[2] if len(sys.argv) > 2 else 'dist/IENative-Wizard-IE9-Test-20261130-r40')
out = root / 'reports/ie9-functional' / sys.argv[1]
out.mkdir(parents=True, exist_ok=False)
rows = []
server = subprocess.Popen([str(package / 'IE9DownloadServer.exe'), str(package / 'tests'), '0', '9'],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                          creationflags=subprocess.CREATE_NO_WINDOW)
try:
    first = server.stdout.readline()
    assert first.startswith('LOCAL_TEST_URL='), first
    base = first.strip().split('=', 1)[1].rsplit('/', 1)[0]
    def collect():
        with (out / 'native-server.txt').open('w') as log:
            log.write(first)
            for line in server.stdout: log.write(line)
    thread = threading.Thread(target=collect)
    thread.start()
    for scenario in ('download-save', 'download-save-large', 'download-save-repeat', 'download-save-zip', 'download-cancel', 'navigation', 'tabs', 'refresh'):
        report = out / (scenario + '.txt')
        saved = out / (scenario + '.bin')
        command = [str(package / 'IE9DownloadTest.exe'), str(package / 'runtime/ie9-private/iexplore.exe'), str(report), base, scenario, str(saved), '30']
        if scenario == 'download-save-zip': command.append('--expected-fixture=' + str(package / 'tests/download/fixture.zip'))
        run = subprocess.run(command, capture_output=True,
                             timeout=120, creationflags=subprocess.CREATE_NO_WINDOW)
        (out / (scenario + '.console.txt')).write_bytes(run.stdout + run.stderr)
        row = json.loads(Path(str(report) + '.result.json').read_text())
        row.update(scenario=scenario, exit_code=run.returncode)
        loaded = [Path(line[7:]) for line in report.read_text().splitlines() if line.startswith('MODULE ')]
        expected = ('ieframe.dll', 'mshtml.dll', 'jscript9.dll', 'i9rtutil.dll', 'u9lmon.dll', 'w9ninet.dll')
        runtime = (package / 'runtime/ie9-private').resolve()
        row['private_ie9_core_only'] = all(len([p for p in loaded if p.name.lower() == name]) == 1 and all(p.resolve().parent == runtime for p in loaded if p.name.lower() == name) for name in expected)
        if scenario.startswith('download-save'):
            data = bytes((i * 31 + 17) % 256 for i in range(65536)) * (64 if scenario == 'download-save-large' else 1)
            if scenario == 'download-save-zip': data = (package / 'tests/download/fixture.zip').read_bytes()
            row['download_bytes_match'] = saved.exists() and saved.read_bytes() == data
            row['saved_sha256'] = hashlib.sha256(saved.read_bytes()).hexdigest() if saved.exists() else None
            if scenario == 'download-save-repeat':
                second = Path(str(saved) + '.second.bin')
                row['download_bytes_match'] &= second.exists() and second.read_bytes() == data
        rows.append(row)
        print(json.dumps(row), flush=True)
finally:
    server.terminate()
    server.wait(timeout=10)
    if 'thread' in locals(): thread.join(timeout=10)
    server.stdout.close()
    (out / 'summary.json').write_text(json.dumps(rows, indent=2))
raise SystemExit(0 if len(rows) == 8 and all(r['verification_passed'] and r['exit_code'] == 0 and r['private_ie9_core_only'] and r.get('download_bytes_match', True) for r in rows) else 1)
