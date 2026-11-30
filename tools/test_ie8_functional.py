"""Loopback-only native IE8 functional tests; never replace runtime files."""
import argparse
from collections import Counter
import functools
import hashlib
import http.server
import json
from pathlib import Path
import subprocess
import threading
import time
import uuid
import winreg
from urllib.parse import urlsplit

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('name')
parser.add_argument('--version', type=int, choices=(8,9), default=8)
parser.add_argument('--runtime', type=Path)
parser.add_argument('--harness', type=Path, default=Path('build/Release/IEFunctionalTest.exe'))
parser.add_argument('--scenarios', nargs='+', default=['navigation', 'tabs', 'download-cancel', 'refresh'])
parser.add_argument('--cycles', type=int, default=50)
parser.add_argument('--visible', action='store_true', help='Use an owned visible browser window for dialogs that require foreground activation')
parser.add_argument('--manual-save', action='store_true', help='Wait for real UI interaction and verify the saved file; implies --visible')
parser.add_argument('--diagnose-background-save', action='store_true', help='Explicitly reproduce the inactive-desktop activation-guard failure')
parser.add_argument('--native-ie9-save', action='store_true', help='Exercise the original IE9 notification bar and Save As picker')
args = parser.parse_args()
if args.native_ie9_save and args.version != 9:
    parser.error('--native-ie9-save is only available for IE9')
if args.runtime is None:
    args.runtime = Path('runtime/ie9-private-view' if args.version == 9 else 'runtime/ie8-private')
if any(s.startswith('download-save') for s in args.scenarios) and not (args.manual_save or args.diagnose_background_save or args.native_ie9_save):
    parser.error('Save requires real foreground interaction: use --manual-save; inactive-desktop guard diagnostics require --diagnose-background-save')
if Path(args.name).name != args.name or args.name in ('.', '..'):
    parser.error('name must be a directory name')
out = root / f'reports/ie{args.version}-functional' / args.name
out.mkdir(parents=True, exist_ok=False)
payload = bytes((i * 31 + 17) % 256 for i in range(65536))
(out / 'expected-payload.bin').write_bytes(payload)
counts = Counter()
lock = threading.Lock()
download_name = 'ienative-local-test-' + uuid.uuid4().hex + '.bin'

def default_download_directory():
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\Microsoft\Internet Explorer\Main', 0,
                            winreg.KEY_READ | winreg.KEY_WOW64_32KEY) as key:
            directory, _ = winreg.QueryValueEx(key, 'Default Download Directory')
            return Path(directory)
    except FileNotFoundError:
        import ctypes
        from ctypes import wintypes
        class GUID(ctypes.Structure):
            _fields_ = [('a', wintypes.DWORD), ('b', wintypes.WORD), ('c', wintypes.WORD), ('d', ctypes.c_ubyte * 8)]
        folder = GUID.from_buffer_copy(uuid.UUID('374de290-123f-4565-9164-39c4925e467b').bytes_le)
        result = ctypes.c_wchar_p()
        shell = ctypes.windll.shell32
        hr = shell.SHGetKnownFolderPath(ctypes.byref(folder), 0, None, ctypes.byref(result))
        if hr != 0:
            raise OSError('Cannot resolve Downloads directory', hr)
        try:
            return Path(result.value)
        finally:
            ctypes.windll.ole32.CoTaskMemFree(result)

class Handler(http.server.SimpleHTTPRequestHandler):
    def handle(self):
        try:
            super().handle()
        except (ConnectionResetError, BrokenPipeError, ConnectionAbortedError):
            self.log_message('CONNECTION_CLOSED %s', self.path if hasattr(self, 'path') else '')

    def log_message(self, fmt, *items):
        with lock, (out / 'http.txt').open('a') as stream:
            stream.write((fmt % items) + '\n')

    def do_GET(self):
        path = urlsplit(self.path).path
        with lock:
            counts[path] += 1
            sequence = counts[path]
        if path == '/redirect':
            self.send_response(302)
            self.send_header('Location', '/redirect-target.html')
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        if path.startswith('/download/'):
            slow = path.endswith('slow.bin')
            data = payload * (32 if slow else 64 if path.endswith('large.bin') else 1)
            self.send_response(200)
            self.send_header('Content-Type', 'application/octet-stream')
            filename = download_name if args.version == 9 else 'local-fixture.bin'
            self.send_header('Content-Disposition', 'attachment; filename="' + filename + '"')
            self.send_header('Content-Length', str(len(data)))
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            try:
                for index in range(0, len(data), 4096):
                    self.wfile.write(data[index:index+4096])
                    self.wfile.flush()
                    if slow:
                        time.sleep(.05)
            except (ConnectionResetError, BrokenPipeError, ConnectionAbortedError):
                self.log_message('TRANSFER_CLOSED %s', path)
            return
        pages = {'/page-a.html': 'A', '/page-b.html': 'B', '/page-c.html': 'C',
                 '/page-d.html': 'D', '/redirect-target.html': 'REDIRECT',
                 '/missing': 'MISSING', '/form.html': 'FORM'}
        if path in pages:
            data = (root / f'tests/ie{args.version}-functional.html').read_text().replace(
                '@PAGE@', pages[path]).replace('@SEQUENCE@', str(sequence)).encode()
            self.send_response(404 if path == '/missing' else 200)
            self.send_header('Content-Type', 'text/html; charset=utf-8')
            self.send_header('Content-Length', str(len(data)))
            self.send_header('Cache-Control', 'no-store, no-cache, must-revalidate')
            self.end_headers()
            self.wfile.write(data)
            return
        if path == '/child.html':
            data = b'<html><body>Original engine child frame</body></html>'
            self.send_response(200)
            self.send_header('Content-Type', 'text/html')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        super().do_GET()

server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(
    Handler, directory=str(root / 'tests')))
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
rows = []
try:
    for scenario in args.scenarios:
        report = out / (scenario + '.txt')
        saved = out / (scenario + '.bin')
        native_saved = default_download_directory() / download_name if scenario == 'download-save-default' else saved
        if native_saved.exists():
            raise RuntimeError('Refusing to overwrite existing download: ' + str(native_saved))
        command = [str((root / args.harness).resolve()),
                   str((root / args.runtime / 'iexplore.exe').resolve()), str(report),
                   f'http://127.0.0.1:{server.server_port}', scenario, str(native_saved), str(args.cycles)]
        if args.visible or args.manual_save:
            command.append('--visible')
        if args.manual_save:
            command.append('--manual-save')
            print(f'In the visible IE{args.version} test window, click Download local inert data, then Save. Save the file to: {saved}', flush=True)
        completed = subprocess.run(command, capture_output=True, timeout=max(660 if args.manual_save else 90, args.cycles * 4),
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        (out / (scenario + '.console.txt')).write_bytes(completed.stdout + completed.stderr)
        row = json.loads(Path(str(report) + '.result.json').read_text())
        row.update(scenario=scenario, exit_code=completed.returncode)
        modules = [Path(line[7:]) for line in report.read_text().splitlines()
                   if line.startswith('MODULE ') and line.lower().endswith('\\mshtml.dll')]
        row['private_mshtml_only'] = len(modules) == 1 and modules[0].resolve() == (root / args.runtime / 'mshtml.dll').resolve()
        if args.version == 9:
            loaded = [Path(line[7:]) for line in report.read_text().splitlines() if line.startswith('MODULE ')]
            expected = ('ieframe.dll','mshtml.dll','jscript9.dll','i9rtutil.dll','u9lmon.dll','w9ninet.dll')
            runtime = (root / args.runtime).resolve()
            row['private_ie9_core_only'] = all(len([p for p in loaded if p.name.lower()==name])==1 and all(p.resolve().parent==runtime for p in loaded if p.name.lower()==name) for name in expected)
        if native_saved != saved and native_saved.exists():
            # Move only this run's unique inert fixture; never change IE preferences.
            with saved.open('xb') as target:
                target.write(native_saved.read_bytes())
            if saved.read_bytes() == native_saved.read_bytes():
                native_saved.unlink()
            row['native_default_save_path'] = str(native_saved)
        if scenario.startswith('download-save'):
            row['saved_sha256'] = hashlib.sha256(saved.read_bytes()).hexdigest() if saved.exists() else None
            expected = payload * (64 if scenario == 'download-save-large' else 1)
            row['download_bytes_match'] = saved.exists() and saved.read_bytes() == expected
            if scenario == 'download-save-repeat':
                second = Path(str(saved) + '.second.bin')
                row['second_saved_sha256'] = hashlib.sha256(second.read_bytes()).hexdigest() if second.exists() else None
                row['download_bytes_match'] &= second.exists() and second.read_bytes() == payload
        rows.append(row)
        print(json.dumps(row), flush=True)
finally:
    server.shutdown()
    server.server_close()
    thread.join()
    (out / 'summary.json').write_text(json.dumps(rows, indent=2))
    (out / 'request-counts.json').write_text(json.dumps(counts, indent=2))
raise SystemExit(0 if all(row['verification_passed'] and row['private_mshtml_only'] and row.get('private_ie9_core_only',True)
                         and row.get('download_bytes_match', True) for row in rows) else 1)
