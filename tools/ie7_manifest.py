"""Convert Microsoft's IE7 INF COM declarations to a private activation manifest."""
import re
import struct
import uuid
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
version = int(sys.argv[1]) if len(sys.argv)>1 else 7
if version not in (7,8):
    raise ValueError('Expected browser version 7 or 8')
browser = f'ie{version}'
text = (root / f'downloads/{browser}-extracted/update/update.inf').read_text(encoding='cp1252')
classes, models, interfaces = {}, {}, {}
for line in text.splitlines():
    m = re.search(r'HKCR,"CLSID\\(\{[^}]+\})\\InProcServer32",,0x00000000,"%11%\\([^"\\]+)"', line, re.I)
    if m and (root / f'runtime/{browser}' / m[2]).exists():
        classes[m[1].upper()] = m[2].lower()
    m = re.search(r'HKCR,"CLSID\\(\{[^}]+\})\\InProcServer32","ThreadingModel",0x00000000,"([^"]+)"', line, re.I)
    if m:
        models[m[1].upper()] = m[2]
    m = re.search(r'HKCR,"Interface\\(\{[^}]+\})(?:\\([^"\\]+))?",,0x00000000,"([^"]*)"', line, re.I)
    if m:
        interfaces.setdefault(m[1].upper(), {})[m[2] or 'name'] = m[3]
classes['{C90250F3-4D7D-4991-9B69-A5C5BC1C2AE6}'] = 'ieproxy.dll'
models['{C90250F3-4D7D-4991-9B69-A5C5BC1C2AE6}'] = 'Both'
for clsid, dll in {
    '{F414C260-6AC0-11CF-B6D1-00AA00BBBB58}': 'jscript.dll',
    '{F414C261-6AC0-11CF-B6D1-00AA00BBBB58}': 'jscript.dll',
    '{F414C262-6AC0-11CF-B6D1-00AA00BBBB58}': 'jscript.dll',
    '{B54F3741-5B07-11CF-A4B0-00AA004A55E8}': 'vbscript.dll',
}.items():
    classes[clsid], models[clsid] = dll, 'Both'
# IE7 adds tab interfaces through ieproxy's self-registration, beyond the INF.
# Read its MIDL ProxyFileInfo tables as data; never call DllRegisterServer.
pe = PE(root / f'runtime/{browser}/ieproxy.dll')
base = pe.u32(pe.dirs - 96 + 28)
matches = list(re.finditer(rb'\x8b\x45\x08\xc7\x00(.{4})\x8b\x45\x0c\xc7\x00(.{4})', pe.data, re.S))
if len(matches) != 1:
    raise RuntimeError('Unrecognized IE7 GetProxyDllInfo implementation')
tables, factory_address = [struct.unpack('<I', v)[0] for v in matches[0].groups()]
def uint(address):
    return pe.u32(pe.offset(address - base))
def guid(address):
    offset = pe.offset(address - base)
    return '{' + str(uuid.UUID(bytes_le=pe.data[offset:offset + 16])).upper() + '}'
factory = guid(factory_address)
if version==8:
    if factory!='{A4A1A128-768F-41E0-BF75-E4FDDD701CBA}':
        raise RuntimeError('Unexpected IE8 proxy factory')
    classes.pop('{C90250F3-4D7D-4991-9B69-A5C5BC1C2AE6}',None)
    classes[factory],models[factory]='ieproxy.dll','Both'
    # IE8 asks the desktop shell to create this view. Its installer INF leaves
    # the existing registration in place, which points at modern IE on the host.
    classes['{C2EA74E0-0ED2-11CF-A9BB-00AA004AE837}']='i8view.dll'
    models['{C2EA74E0-0ED2-11CF-A9BB-00AA004AE837}']='Apartment'
if classes.get(factory) != 'ieproxy.dll':
    raise RuntimeError('Unexpected IE7 proxy factory')
for index in range(128):
    table = uint(tables + index * 4)
    if not table:
        break
    stubs, names = uint(table + 4), uint(table + 8)
    count = pe.u16(pe.offset(table - base) + 20)
    if count > 2048:
        raise RuntimeError('Invalid MIDL table size')
    for item in range(count):
        stub = uint(stubs + item * 4)
        interfaces[guid(uint(stub))] = {
            'name': pe.string(uint(names + item * 4) - base),
            'NumMethods': str(uint(stub + 8)), 'ProxyStubClsid32': factory,
        }
ns = 'urn:schemas-microsoft-com:asm.v1'
ET.register_namespace('', ns)
assembly = ET.Element(f'{{{ns}}}assembly', manifestVersion='1.0')
ET.SubElement(assembly, f'{{{ns}}}assemblyIdentity', version='7.0.5730.13' if version==7 else '8.0.6001.18702', processorArchitecture='x86', name=f'IENative.IE{version}.Private', type='win32')
files = {}
for clsid, dll in sorted(classes.items()):
    if dll not in files:
        files[dll] = ET.SubElement(assembly, f'{{{ns}}}file', name=dll)
    ET.SubElement(files[dll], f'{{{ns}}}comClass', clsid=clsid, threadingModel=models.get(clsid, 'Apartment'))
count = 0
for iid, props in sorted(interfaces.items()):
    factory = props.get('ProxyStubClsid32', '').upper()
    if factory not in classes:
        continue
    attrs = {'iid': iid, 'name': props.get('name', 'Interface'), 'proxyStubClsid32': factory}
    if 'NumMethods' in props and int(props['NumMethods']) >= 3:
        attrs['numMethods'] = props['NumMethods']
    # One private factory serves many interfaces. External mappings reference
    # its comClass without defining the same factory hundreds of times.
    ET.SubElement(assembly, f'{{{ns}}}comInterfaceExternalProxyStub', attrs)
    count += 1
from modern_manifest import add_awareness,add_native_controls
add_awareness(assembly)
if version==7:add_native_controls(assembly)
ET.indent(assembly)
ET.ElementTree(assembly).write(root / f'src/{browser}-private.manifest', encoding='utf-8', xml_declaration=True)
print(len(classes), 'classes;', count, 'private proxy mappings')
