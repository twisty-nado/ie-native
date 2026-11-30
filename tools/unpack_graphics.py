"""Decode Microsoft's signed update payload as data, without running its setup."""
import ctypes
import re
import sys
from pathlib import Path

folder = Path(sys.argv[1]).resolve()
api = ctypes.WinDLL('mspatcha', use_last_error=True).ApplyPatchToFileW
api.argtypes = [ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_ulong]
api.restype = ctypes.c_int
for line in (folder / '_sfx_manifest_').read_text().splitlines():
    if '=' not in line:
        continue
    fields = re.findall(r'"([^\"]+)"', line)
    if len(fields) != 3:
        continue
    destination, patch, base = [(folder / p).resolve() for p in fields]
    for path in (destination, patch, base):
        if not path.is_relative_to(folder):
            raise RuntimeError('Update member escapes extraction directory')
    destination.parent.mkdir(parents=True, exist_ok=True)
    if not api(str(patch), str(base), str(destination), 0):
        raise ctypes.WinError(ctypes.get_last_error())
    if destination == folder / 'SP3GDR' / 'shell32.dll':
        print(destination)
        break
else:
    raise RuntimeError('The graphics source was not found in the update')
