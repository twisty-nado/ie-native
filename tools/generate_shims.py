"""Generate app-local export forwarders; no system binaries are changed."""
from pathlib import Path
import struct
import os
import json
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
output = root / 'src' / 'generated'
output.mkdir(exist_ok=True)
system = Path(os.environ['WINDIR']) / 'SysWOW64'
if not system.exists():
    system = Path(os.environ['WINDIR']) / 'System32'


def exports(path):
    pe = PE(path)
    rva = pe.u32(pe.dirs)
    off = pe.offset(rva)
    base, count, names, functions, nameptr, ordptr = struct.unpack_from('<6I', pe.data, off + 16)
    labels = {}
    for i in range(names):
        name = pe.string(pe.u32(pe.offset(nameptr) + i * 4))
        index = pe.u16(pe.offset(ordptr) + i * 2)
        labels.setdefault(index, []).append(name)
    for i in range(count):
        if pe.u32(pe.offset(functions) + i * 4):
            yield base + i, labels.get(i, [])


configs = [
    ('i6shim', root / 'runtime/ie6/shlwapi.dll', 'i6lwapi', {
        'AssocQueryStringA': '_CompatAssocQueryStringA@24',
        'AssocQueryStringW': '_CompatAssocQueryStringW@24',
        'AssocQueryStringByKeyA': '_CompatAssocQueryStringByKeyA@24',
        'AssocQueryStringByKeyW': '_CompatAssocQueryStringByKeyW@24',
        'AssocQueryKeyA': '_CompatAssocQueryKeyA@20',
        'AssocQueryKeyW': '_CompatAssocQueryKeyW@20',
    }),
    ('ole6x', system / 'ole32.dll', 'ole32', {'CoCreateInstance': '_CompatCoCreateInstance@20'}),
    ('u6er32', system / 'user32.dll', 'user32', {
        'CreateWindowExW': '_CompatCreateWindowExW@48', 'CreateWindowExA': '_CompatCreateWindowExA@48',
        'DialogBoxParamW': '_CompatDialogBoxParamW@20',
        'LoadImageW': '_CompatLoadImageW@24', 'LoadImageA': '_CompatLoadImageA@24',
        'LoadBitmapW': '_CompatLoadBitmapW@8', 'LoadBitmapA': '_CompatLoadBitmapA@8',
    }),
    ('i6shell', system / 'shell32.dll', 'shell32', {121: '_CompatFlushClipboard@0', 'SHGetDesktopFolder': '_CompatSHGetDesktopFolder@4', 'SHBindToParent': '_CompatSHBindToParent@16'}),
]
ie7 = root / 'runtime/ie7/shlwapi.dll'
if ie7.exists():
    configs.append(('i7shim', ie7, 'i7lwapi', configs[0][3]))
configs.append(('k7rnel32', system / 'kernel32.dll', 'kernel32', {
    'GetVersionExW': '_CompatGetVersionExW@4', 'GetVersionExA': '_CompatGetVersionExA@4',
    'GetVersion': '_CompatGetVersion@0',
}))
configs.append(('u7theme', system / 'uxtheme.dll', 'uxtheme', {'OpenThemeData': '_CompatOpenThemeData@8','IsCompositionActive':'_CompatIsCompositionActive@0'}))
ie8 = root / 'runtime/ie8/shlwapi.dll'
if ie8.exists():
    configs.append(('i8shim', ie8, 'i8lwapi', configs[0][3]))
configs.append(('k8rnel32', system / 'kernel32.dll', 'kernel32', next(c[3] for c in configs if c[0]=='k7rnel32')))
configs.append(('u8theme', system / 'uxtheme.dll', 'uxtheme', {'OpenThemeData': '_CompatOpenThemeData@8','IsCompositionActive':'_CompatIsCompositionActive@0'}))
configs.append(('a8vapi32', system / 'advapi32.dll', 'advapi32', {
    'RegQueryValueExW': '_CompatRegQueryValueExW@24', 'RegQueryValueExA': '_CompatRegQueryValueExA@24',
    'RegGetValueW': '_CompatRegGetValueW@28', 'RegGetValueA': '_CompatRegGetValueA@28',
}))
for library, path, target, overrides in configs:
    rows = []
    for ordinal, names in exports(path):
        override = overrides.get(ordinal)
        for name in names:
            override = overrides.get(name, override)
        rows.append({'ordinal': ordinal, 'names': names, 'target': override or f'{target}.' + (names[0] if names else f'#{ordinal}')})
    (output / (library + '.json')).write_text(json.dumps({'library': library, 'exports': rows}, indent=2), encoding='ascii')
    print(library, 'exports:', len(rows))
(output/'i8view.json').write_text(json.dumps({'library':'i8view','exports':[{'ordinal':1,'names':['DllGetClassObject'],'target':'_CompatDocViewGetClassObject@12'}]},indent=2))
