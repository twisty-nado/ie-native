"""Reconstruct CBS CIX payloads as data, checking every declared SHA-1/length.

The CAB must already be extracted. Does not install/register/execute payloads.
"""
from pathlib import Path, PureWindowsPath
import argparse
import ctypes as c
import hashlib
import xml.etree.ElementTree as ET

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('source',type=Path)
parser.add_argument('target',type=Path)
parser.add_argument('--match',nargs='+',help='Reconstruct only these basenames and their required bases')
args=parser.parse_args()
args.target.mkdir(exist_ok=False)
ns={'c':'urn:ContainerIndex'}
files={e.get('id'):e for e in ET.parse(args.source/'_manifest_.cix.xml').findall('.//c:File',ns)}
class Input(c.Structure):
    _fields_=[('data',c.c_void_p),('size',c.c_size_t),('editable',c.c_int)]
class Output(c.Structure):
    _fields_=[('data',c.c_void_p),('size',c.c_size_t)]
delta=c.WinDLL('msdelta',use_last_error=True)
delta.ApplyDeltaB.argtypes=[c.c_int64,Input,Input,c.POINTER(Output)]
delta.DeltaFree.argtypes=[c.c_void_p]
cache={}
def unpack(identifier):
    if identifier in cache:return cache[identifier]
    e=files[identifier];change=e.find('c:Delta',ns)
    if change is None:
        data=(args.source/e.get('name')).read_bytes()
    else:
        patch=change.find('c:Source',ns)
        if patch is None:
            data=unpack(change.find('c:Basis',ns).get('file'))
        else:
            assert patch.get('type') in ('PA30','RAW')
            raw=(args.source/patch.get('name')).read_bytes()
            assert hashlib.sha1(raw).hexdigest()==patch.find('c:Hash',ns).get('value').lower()
            if patch.get('type')=='RAW':data=raw
            else:
                basis=change.find('c:Basis',ns);source=b'' if basis is None else unpack(basis.get('file'))
                a=c.create_string_buffer(source);b=c.create_string_buffer(raw);out=Output()
                if not delta.ApplyDeltaB(0,Input(c.addressof(a),len(source),False),Input(c.addressof(b),len(raw),False),c.byref(out)):
                    raise c.WinError(c.get_last_error())
                try:data=c.string_at(out.data,out.size)
                finally:delta.DeltaFree(out.data)
    assert len(data)==int(e.get('length')),e.get('name')
    assert hashlib.sha1(data).hexdigest()==e.find('c:Hash',ns).get('value').lower(),e.get('name')
    relative=PureWindowsPath(e.get('name'))
    assert not relative.is_absolute() and '..' not in relative.parts
    target=args.target/Path(*relative.parts);target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
    cache[identifier]=data
    return data
for identifier,e in files.items():
    if not args.match or PureWindowsPath(e.get('name')).name.lower() in [n.lower() for n in args.match]:unpack(identifier)
print('Reconstructed and verified',len(cache),'files in',args.target)
