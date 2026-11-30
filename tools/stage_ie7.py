"""Stage the original IE7 payload privately. Never install or register it globally."""
import hashlib
import json
import re
import shutil
import subprocess
import os
import sys
from pathlib import Path
from ie7_resources import icon

root = Path(__file__).resolve().parents[1]
version = 8 if '--version=8' in sys.argv else 7
source = root / f'runtime/ie{version}'
target = root / f'runtime/ie{version}-private'
for arg in sys.argv[1:]:
    if arg.startswith('--target='):
        target = (root / 'runtime' / arg.split('=', 1)[1]).resolve()
        if target.parent != (root / 'runtime').resolve() or target == source.resolve():
            raise RuntimeError('The private target must be a separate directory under runtime')
target.mkdir(parents=True, exist_ok=True)
(target / f'ie{version}-original.ico').write_bytes(icon(source / 'iexplore.exe', 7))
replacements = {'uxtheme.dll': 'u7theme.dll', 'kernel32.dll': 'k7rnel32.dll', 'wininet.dll': 'i7winet.dll', 'shlwapi.dll': 'i7shimx.dll',
                'ole32.dll': 'ole6x.dll', 'user32.dll': 'u6er32.dll', 'shell32.dll': 'i6shell.dll'}
if version == 8:
    replacements = {old: new.replace('7', '8') for old,new in replacements.items()}
    replacements['advapi32.dll'] = 'a8vapi32.dll'
changes = []
for file in source.iterdir():
    if not file.is_file():
        continue
    name = file.name
    if name.lower() in ('wininet.dll', 'wininet.dll.mui'):
        name = f'i{version}winet.dll' + ('.mui' if name.lower().endswith('.mui') else '')
    dest = target / name
    data = file.read_bytes()
    patched = bytearray(data)
    offsets = []
    if file.suffix.lower() in ('.dll', '.exe', '.cpl', '.ocx'):
        for old, new in replacements.items():
            for encoding in ('ascii', 'utf-16le'):
                before, after = old.encode(encoding), new.encode(encoding)
                assert len(before) == len(after)
                end = b'\0' if encoding == 'ascii' else b'\0\0'
                for match in re.finditer(re.escape(before + end), data, re.IGNORECASE):
                    offset = match.start()
                    patched[offset:offset + len(after)] = after
                    offsets.append({'offset': offset, 'from': old, 'to': new, 'encoding': encoding})
    dest.write_bytes(patched)
    if file.name.endswith('.mui'):
        localized = target / 'en-US' / name
        localized.parent.mkdir(exist_ok=True)
        shutil.copy2(dest, localized)
    changes.append({'file': file.name, 'staged_file': name, 'patches': offsets,
                    'original_sha256': hashlib.sha256(data).hexdigest(),
                    'staged_sha256': hashlib.sha256(patched).hexdigest()})
shutil.copy2(target / 'shlwapi.dll', target / f'i{version}lwapi.dll')
for name in (f'i{version}shim', 'ole6x', 'u6er32', 'i6shell', f'k{version}rnel32', f'u{version}theme'):
    shutil.copy2(root / 'build/Release' / (name + '.dll'), target / (f'i{version}shimx.dll' if name == f'i{version}shim' else name + '.dll'))
if version==8:
    shutil.copy2(root / 'build/Release/a8vapi32.dll', target / 'a8vapi32.dll')
    shutil.copy2(root / 'build/Release/i8view.dll', target / 'i8view.dll')
manifest = root / f'src/ie{version}-private.manifest'
sdk = Path(os.environ['ProgramFiles(x86)']) / 'Windows Kits/10/bin'
mt = sorted(sdk.glob('*/x86/mt.exe'), reverse=True)[0]
subprocess.run([str(mt), '-nologo', '-manifest', str(manifest), '-outputresource:' + str(target / 'iexplore.exe') + ';#1'], check=True)
for row in changes:
    if row['file'] == 'iexplore.exe':
        row['embedded_manifest'] = f'src/ie{version}-private.manifest'
        row['staged_sha256'] = hashlib.sha256((target / 'iexplore.exe').read_bytes()).hexdigest()
(root / 'reports' / (target.name + '-patches.json')).write_text(json.dumps(changes, indent=2))
print(target)
