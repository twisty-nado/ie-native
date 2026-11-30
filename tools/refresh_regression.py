"""Run local refresh diagnostics against an explicitly selected private runtime.

Each invocation creates a new report directory and refuses to overwrite evidence.
Example: python tools/refresh_regression.py baseline runtime/ie6-private --repeat 3
"""
import argparse
import functools
import http.server
import json
from pathlib import Path
import subprocess
import threading

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('name')
parser.add_argument('runtime', type=Path)
parser.add_argument('--repeat', type=int, default=1)
parser.add_argument('--page', default='refresh-recalc.html')
parser.add_argument('--count', type=int, default=50)
parser.add_argument('--delay', type=int, default=100)
parser.add_argument('--version', type=int, default=6, choices=[6, 7, 8])
parser.add_argument('--markers', action='store_true')
parser.add_argument('--harness', type=Path, default=Path('build/Release/IENormalTest.exe'))
args = parser.parse_args()
if Path(args.name).name != args.name or args.name in ('.', '..'):
    parser.error('name must be a single directory name')
out = root / 'reports/refresh-fix' / args.name
out.mkdir(parents=True, exist_ok=False)
rows = []

class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, fmt, *items):
        with (out / 'http.txt').open('a') as stream:
            stream.write((fmt % items) + '\n')

server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(
    Handler, directory=str(root / 'tests')))
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
try:
    for index in range(args.repeat):
        report = out / f'run-{index + 1}.txt'
        command = [str((root / args.harness).resolve()),
                   str((root / args.runtime / 'iexplore.exe').resolve()), str(report),
                   f'--url=http://127.0.0.1:{server.server_port}/{args.page}',
                   f'--refresh-count={args.count}', f'--refresh-delay={args.delay}']
        if args.markers:
            command.append('--assert-local-page')
        completed = subprocess.run(command, capture_output=True, timeout=90,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        report.with_suffix('.console.txt').write_bytes(completed.stdout + completed.stderr)
        row = json.loads(Path(str(report) + '.result.json').read_text())
        modules = [line[7:] for line in report.read_text().splitlines()
                   if line.startswith('MODULE ') and line.lower().endswith('\\mshtml.dll')]
        expected = (root / args.runtime / 'mshtml.dll').resolve()
        row['private_mshtml_only'] = len(modules) == 1 and Path(modules[0]).resolve() == expected
        row.update(exit_code=completed.returncode, run=index+1, version=args.version)
        rows.append(row)
        print(json.dumps(row), flush=True)
finally:
    server.shutdown()
    server.server_close()
    thread.join()
    (out / 'summary.json').write_text(json.dumps(rows, indent=2))
raise SystemExit(0 if all(r['exit_code'] == 0 and r['private_mshtml_only'] for r in rows) else 1)
