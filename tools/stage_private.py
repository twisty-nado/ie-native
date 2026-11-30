"""Stage IE6 with app-local compatibility and registration-free COM.

Equal-length DLL-name patches cover static imports, delayed imports and
dynamic-load strings. Original binaries remain under runtime/ie6; mutations
and the data-only graphics source are recorded in the patch manifest.
"""
import hashlib
import json
import shutil
import sys
import re
import subprocess
import os
from pathlib import Path
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
normal = '--legacy-debug-runtime' not in sys.argv
source = root / 'runtime' / 'ie6'
target = root / 'runtime' / 'ie6-private'
target.mkdir(exist_ok=True)
changes = []
for file in source.iterdir():
    if not file.is_file() or '.local' in file.name:
        continue
    dest = target / ('i6winet.dll' if file.name.lower() == 'wininet.dll' else file.name)
    shutil.copy2(file, dest)
    if file.suffix.lower() not in ('.dll', '.exe', '.cpl', '.ocx'):
        continue
    pe = PE(file)
    data = bytearray(pe.data)
    offsets = []
    replacements = {'shlwapi.dll': 'i6lwapi.dll', 'wininet.dll': 'i6winet.dll'}
    if normal:
        replacements.update({'shlwapi.dll': 'i6shimx.dll', 'ole32.dll': 'ole6x.dll', 'user32.dll': 'u6er32.dll', 'shell32.dll': 'i6shell.dll'})
    # Equal-length DLL-name literals cover normal/delay descriptors and old
    # code's dynamic LoadLibrary/GetModuleHandle strings. Never touch host DLLs.
    for original, replacement in replacements.items():
        for encoding in ('ascii', 'utf-16le'):
            before = original.encode(encoding)
            after = replacement.encode(encoding)
            assert len(before) == len(after)
            terminator = b'\0' if encoding == 'ascii' else b'\0\0'
            for match in re.finditer(re.escape(before + terminator), pe.data, re.IGNORECASE):
                off = match.start()
                data[off:off + len(after)] = after
                offsets.append({'offset': off, 'from': original, 'to': replacement, 'encoding': encoding})
    dest.write_bytes(data)
    changes.append({'file': file.name, 'staged_file': dest.name, 'dll_name_patches': offsets,
                    'original_sha256': hashlib.sha256(pe.data).hexdigest(),
                    'experiment_sha256': hashlib.sha256(data).hexdigest()})
shutil.copy2(target / 'shlwapi.dll', target / 'i6lwapi.dll')
stale_wininet = target / 'wininet.dll'
if stale_wininet.exists():
    stale_wininet.replace(target / 'wininet.dll.unused')
active_local = target / 'iexplore.exe.local'
if active_local.exists():
    active_local.replace(target / 'iexplore.exe.local.disabled')

sdk_bin = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')) / 'Windows Kits' / '10' / 'bin'
mt = next(iter(sorted(sdk_bin.glob('*/x86/mt.exe'), reverse=True)), None)
if mt is None:
    raise RuntimeError('Windows SDK mt.exe is required to embed private COM mappings')
subprocess.run([str(mt), '-nologo', '-manifest', str(root / 'src' / 'ie6-private.manifest'),
                '-outputresource:' + str(target / 'iexplore.exe') + ';#1'], check=True)
for row in changes:
    if row['file'] == 'iexplore.exe':
        row['embedded_manifest'] = 'src/ie6-private.manifest'
        row['experiment_sha256'] = hashlib.sha256((target / 'iexplore.exe').read_bytes()).hexdigest()
for name in ('i6shim', 'ole6x', 'u6er32', 'i6shell', 'ie6diagnostics'):
    shim = root / 'build' / 'Release' / (name + '.dll')
    if shim.exists():
        shutil.copy2(shim, target / ('i6shimx.dll' if name == 'i6shim' else name + '.dll'))
graphics = root / 'downloads' / 'shell-xp' / 'SP3GDR' / 'shell32.dll'
if graphics.exists():
    shutil.copy2(graphics, target / 'shellgfx.dll')
    changes.append({'file': 'shellgfx.dll', 'resource_data_only': True, 'source': 'WindowsXP-KB2691442-x86-ENU.exe/SP3GDR/shell32.dll', 'sha256': hashlib.sha256(graphics.read_bytes()).hexdigest()})
(root / 'reports' / 'private-patches.json').write_text(json.dumps(changes, indent=2), encoding='utf-8')
print(target)
