"""Read IE9 CBS COM declarations as data and emit a private activation manifest.

No registry changes or self-registration are performed. Unlike IE7/8, the
Vista IE9 package contains CBS XML manifests rather than an XP update INF.
"""
import json
import re
import struct
import uuid
from pathlib import Path
import xml.etree.ElementTree as ET
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
payload = root / 'runtime/ie9'
source = root / 'downloads/ie9-extracted'
ns = {'a': 'urn:schemas-microsoft-com:asm.v3'}
classes, interfaces = {}, {}
for path in sorted(source.glob('*.manifest')):
    document = ET.parse(path)
    for key in document.findall('.//a:registryKey', ns):
        name = key.get('keyName', '').rstrip('\\')
        values = {v.get('name', ''): v.get('value', '') for v in key.findall('a:registryValue', ns)}
        match = re.fullmatch(r'HKEY_CLASSES_ROOT\\CLSID\\(\{[^}]+\})\\InProcServer32', name, re.I)
        if match and values.get(''):
            dll = values[''].rsplit('\\', 1)[-1].lower()
            if (payload / dll).is_file():
                model = values.get('ThreadingModel', 'Apartment')
                entry = {'dll': dll, 'threadingModel': model}
                clsid = match[1].upper()
                if clsid in classes and classes[clsid] != entry:
                    raise RuntimeError(f'Conflicting COM class {clsid}')
                classes[clsid] = entry
        match = re.fullmatch(r'HKEY_CLASSES_ROOT\\Interface\\(\{[^}]+\})(?:\\([^\\]+))?', name, re.I)
        if match:
            interfaces.setdefault(match[1].upper(), {})[match[2] or 'name'] = values.get('', '')

# CBS declarations omit interfaces registered by IEProxy's self-registration.
# Read its native MIDL tables as data, just as the IE7/8 preparation does.
# Host proxy registrations may describe a different IE ABI and must not serve
# these original private tab/frame/script interfaces.
proxy=PE(payload/'ieproxy.dll')
image_base=proxy.u32(proxy.dirs-96+28)
matches=list(re.finditer(rb'\x8b\x45\x08\xc7\x00(.{4})\x8b\x45\x0c\xc7\x00(.{4})',proxy.data,re.S))
if len(matches)!=1:raise RuntimeError('Unrecognized IE9 GetProxyDllInfo implementation')
tables,factory_address=[struct.unpack('<I',value)[0] for value in matches[0].groups()]
def uint(address):return proxy.u32(proxy.offset(address-image_base))
def guid(address):
    offset=proxy.offset(address-image_base)
    return '{'+str(uuid.UUID(bytes_le=proxy.data[offset:offset+16])).upper()+'}'
factory=guid(factory_address)
if factory!='{A4A1A128-768F-41E0-BF75-E4FDDD701CBA}' or classes.get(factory,{}).get('dll')!='ieproxy.dll':
    raise RuntimeError('Unexpected IE9 proxy factory')
midl_count=0
for index in range(128):
    table=uint(tables+index*4)
    if not table:break
    stubs,names=uint(table+4),uint(table+8)
    count=proxy.u16(proxy.offset(table-image_base)+20)
    if count>2048:raise RuntimeError('Invalid IE9 MIDL table size')
    for item in range(count):
        stub=uint(stubs+item*4)
        interfaces[guid(uint(stub))]={'name':proxy.string(uint(names+item*4)-image_base),'NumMethods':str(uint(stub+8)),'ProxyStubClsid32':factory}
        midl_count+=1

assembly_ns = 'urn:schemas-microsoft-com:asm.v1'
ET.register_namespace('', assembly_ns)
assembly = ET.Element(f'{{{assembly_ns}}}assembly', manifestVersion='1.0')
ET.SubElement(assembly, f'{{{assembly_ns}}}assemblyIdentity', version='9.0.8112.16421', processorArchitecture='x86', name='IENative.IE9.Private', type='win32')
files = {}
for clsid, entry in sorted(classes.items()):
    dll = entry['dll']
    if dll not in files:
        files[dll] = ET.SubElement(assembly, f'{{{assembly_ns}}}file', name=dll)
    ET.SubElement(files[dll], f'{{{assembly_ns}}}comClass', clsid=clsid, threadingModel=entry['threadingModel'])
mapped = 0
for iid, props in sorted(interfaces.items()):
    factory = props.get('ProxyStubClsid32', '').upper()
    if factory not in classes:
        continue
    attrs = {'iid': iid, 'name': props.get('name', 'Interface'), 'proxyStubClsid32': factory}
    methods = props.get('NumMethods', '')
    if methods.isdigit() and int(methods) >= 3:
        attrs['numMethods'] = methods
    ET.SubElement(assembly, f'{{{assembly_ns}}}comInterfaceExternalProxyStub', attrs)
    mapped += 1
ET.SubElement(assembly, f'{{{assembly_ns}}}dependency').append(ET.fromstring('''<dependentAssembly xmlns="urn:schemas-microsoft-com:asm.v1"><assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0" processorArchitecture="x86" publicKeyToken="6595b64144ccf1df" language="*"/></dependentAssembly>'''))
ET.SubElement(assembly, '{urn:schemas-microsoft-com:asm.v3}trustInfo').append(ET.fromstring('''<security xmlns="urn:schemas-microsoft-com:asm.v3"><requestedPrivileges><requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security>'''))
ET.indent(assembly)
ET.ElementTree(assembly).write(root / 'src/ie9-private.manifest', encoding='utf-8', xml_declaration=True)
(root / 'reports/ie9/com-map.json').write_text(json.dumps({'classes': classes, 'interface_count': mapped, 'midl_interface_count':midl_count}, indent=2))
print(len(classes), 'classes;', mapped, 'private proxy mappings')
