"""Check actual loaded modules, file versions and the no-debugger test result."""
import ctypes as c
import hashlib
import json
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
version = 8 if '--version=8' in sys.argv else 7
report = root / f'reports/ie{version}-background-verification.txt'
result = json.loads(Path(str(report) + '.result.json').read_text())
assert result['verification_passed'] and result['local_page_markers_passed'] and not result['debugger_attached']
loaded = [line[7:].strip() for line in report.read_text().splitlines() if line.startswith('MODULE ')]
api = c.WinDLL('version', use_last_error=True)
api.GetFileVersionInfoSizeW.argtypes = [c.c_wchar_p, c.c_void_p]
api.GetFileVersionInfoW.argtypes = [c.c_wchar_p, c.c_ulong, c.c_ulong, c.c_void_p]
api.VerQueryValueW.argtypes = [c.c_void_p, c.c_wchar_p, c.POINTER(c.c_void_p), c.POINTER(c.c_uint)]
modules = []
for name, expected_major in {'ieframe.dll': version, 'mshtml.dll': version, 'urlmon.dll': version, f'i{version}winet.dll': version, 'iertutil.dll': version, 'ieproxy.dll': version, 'jscript.dll': 5}.items():
    matches = [Path(p) for p in loaded if Path(p).name.lower() == name]
    assert len(matches) == 1 and matches[0].parent == root / f'runtime/ie{version}-private', (name, matches)
    path = matches[0]
    size = api.GetFileVersionInfoSizeW(str(path), None)
    data = c.create_string_buffer(size)
    assert size and api.GetFileVersionInfoW(str(path), 0, size, data)
    pointer, length = c.c_void_p(), c.c_uint()
    assert api.VerQueryValueW(data, '\\', c.byref(pointer), c.byref(length))
    fixed = c.cast(pointer, c.POINTER(c.c_uint32))
    file_version = [fixed[2] >> 16, fixed[2] & 65535, fixed[3] >> 16, fixed[3] & 65535]
    assert file_version[0] == expected_major, (name, file_version)
    modules.append({'file': str(path), 'version': file_version, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()})
body = Path(str(report) + '.windows.txt').read_text()
assert f'MSIE {version}.0' in body and 'SCRIPT_MARKER_PASSED: 42' in body
(root / f'reports/ie{version}-runtime-identity.json').write_text(json.dumps({'verification_passed': True, 'debugger_attached': False, 'modules': modules}, indent=2))
print(f'Original private IE{version} modules and JScript verified; page/script passed without a debugger')
