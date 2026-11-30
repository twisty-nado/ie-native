"""Generate only IE9 experiment export metadata; preserve IE6/7/8 metadata."""
import json
import os
import struct
from pathlib import Path
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
system = Path(os.environ['WINDIR']) / 'SysWOW64'
if not system.exists():
    system = Path(os.environ['WINDIR']) / 'System32'
pe = PE(system / 'advapi32.dll')
offset = pe.offset(pe.u32(pe.dirs))
base, count, names, functions, nameptr, ordptr = struct.unpack_from('<6I', pe.data, offset + 16)
labels = {}
for index in range(names):
    name = pe.string(pe.u32(pe.offset(nameptr) + index * 4))
    ordinal = pe.u16(pe.offset(ordptr) + index * 2)
    labels.setdefault(ordinal, []).append(name)
overrides = {'RegQueryValueExW': '_IE9RegQueryValueExW@24', 'RegQueryValueExA': '_IE9RegQueryValueExA@24', 'RegGetValueW': '_IE9RegGetValueW@28', 'RegGetValueA': '_IE9RegGetValueA@28'}
rows = []
for index in range(count):
    if not pe.u32(pe.offset(functions) + index * 4):
        continue
    names = labels.get(index, [])
    target = next((overrides[n] for n in names if n in overrides), None)
    rows.append({'ordinal': base + index, 'names': names, 'target': target or 'advapi32.' + (names[0] if names else '#' + str(base + index))})
(root / 'src/generated/a9vapi32.json').write_text(json.dumps({'library': 'a9vapi32', 'exports': rows}, indent=2))
print('a9vapi32 exports:', len(rows))
(root / 'src/generated/i9view.json').write_text(json.dumps({'library': 'i9view', 'exports': [{'ordinal': 1, 'names': ['DllGetClassObject'], 'target': '_CompatDocViewGetClassObject@12'}]}, indent=2))
ole=json.loads((root/'src/generated/ole6x.json').read_text())
ole['library']='ole9x'
for row in ole['exports']:
    if row['target']=='_CompatCoCreateInstance@20':row['target']='_IE9CoCreateInstance@20'
(root/'src/generated/ole9x.json').write_text(json.dumps(ole,indent=2))
