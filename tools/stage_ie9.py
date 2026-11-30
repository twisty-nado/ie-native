"""Stage an isolated IE9 experiment; never overwrite existing browser runtimes."""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--target', default='ie9-private-initial')
parser.add_argument('--single-process', action='store_true', help='Use an app-local TabProcGrowth read override')
parser.add_argument('--private-view', action='store_true', help='Use the existing native document-view adapter with the private IE9 frame')
parser.add_argument('--isolate-bho', action='store_true', help='Diagnostic experiment only; not used in the release because broad isolation caused IE9 HTTP binding failures')
args = parser.parse_args()
if Path(args.target).name != args.target or not args.target.startswith('ie9-private-'):
    parser.error('target must be a new ie9-private-* directory name')
target = root / 'runtime' / args.target
target.mkdir(exist_ok=False)
replacements = {'urlmon.dll': 'u9lmon.dll', 'iertutil.dll': 'i9rtutil.dll', 'wininet.dll': 'w9ninet.dll'}
if args.single_process:
    replacements['advapi32.dll'] = 'a9vapi32.dll'
if args.isolate_bho:
    replacements['ole32.dll'] = 'ole9x.dll'
changes = []
for source in sorted((root / 'runtime/ie9').iterdir()):
    if not source.is_file():
        continue
    name = source.name
    for old, new in replacements.items():
        if name.lower() in (old, old + '.mui'):
            name = new + ('.mui' if name.lower().endswith('.mui') else '')
            break
    original = source.read_bytes()
    data = bytearray(original)
    edits = []
    if source.suffix.lower() in ('.dll', '.exe', '.cpl', '.ocx'):
        for old, new in replacements.items():
            # Retain a frame-only diagnostic variant. It does not cover helper
            # activation by URLMON and is not the current release policy.
            if old == 'ole32.dll' and source.name.lower() not in ('ieframe.dll','iexplore.exe'):
                continue
            for encoding in ('ascii', 'utf-16le'):
                before, after = old.encode(encoding), new.encode(encoding)
                assert len(before) == len(after)
                terminator = b'\0' if encoding == 'ascii' else b'\0\0'
                for match in re.finditer(re.escape(before + terminator), original, re.I):
                    offset = match.start()
                    data[offset:offset + len(after)] = after
                    edits.append({'offset': offset, 'from': old, 'to': new, 'encoding': encoding})
    dest = target / name
    dest.write_bytes(data)
    if name.endswith('.mui'):
        (target / 'en-US').mkdir(exist_ok=True)
        shutil.copy2(dest, target / 'en-US' / name)
    changes.append({'original_file': source.name, 'staged_file': name, 'original_sha256': hashlib.sha256(original).hexdigest(), 'staged_sha256': hashlib.sha256(data).hexdigest(), 'patches': edits})
manifest = (root / 'src/ie9-private.manifest').read_text(encoding='utf-8')
for old, new in replacements.items():
    manifest = manifest.replace(old, new)
if args.private_view:
    ns = 'urn:schemas-microsoft-com:asm.v1'
    ET.register_namespace('', ns)
    assembly = ET.fromstring(manifest)
    file = ET.SubElement(assembly, f'{{{ns}}}file', name='i9view.dll')
    ET.SubElement(file, f'{{{ns}}}comClass', clsid='{C2EA74E0-0ED2-11CF-A9BB-00AA004AE837}', threadingModel='Apartment')
    ET.indent(assembly)
    manifest = ET.tostring(assembly, encoding='unicode')
private_manifest = target / 'private.manifest'
private_manifest.write_text(manifest, encoding='utf-8')
if args.single_process:
    shutil.copy2(root / 'build-recovery-20261129/bin/a9vapi32.dll', target / 'a9vapi32.dll')
if args.private_view:
    shutil.copy2(root / 'build-recovery-20261129/bin/i9view.dll', target / 'i9view.dll')
if args.isolate_bho:
    shutil.copy2(root / 'build-recovery-20261129/bin/ole9x.dll', target / 'ole9x.dll')
sdk = Path(os.environ['ProgramFiles(x86)']) / 'Windows Kits/10/bin'
mt = sorted(sdk.glob('*/x86/mt.exe'), reverse=True)[0]
subprocess.run([str(mt), '-nologo', '-manifest', str(private_manifest), '-outputresource:' + str(target / 'iexplore.exe') + ';#1'], check=True)
for row in changes:
    if row['original_file'] == 'iexplore.exe':
        row['embedded_manifest'] = 'private.manifest'
        row['staged_sha256'] = hashlib.sha256((target / 'iexplore.exe').read_bytes()).hexdigest()
(root / 'reports/ie9' / (target.name + '-patches.json')).write_text(json.dumps(changes, indent=2))
print(target)
