"""Check the actual Windows activation records for previously missing IE9 IIDs.

Reads the staged executable's embedded manifest through the Windows SxS APIs;
does not execute the browser or change COM registration.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
from pathlib import Path
import uuid

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('runtime',type=Path)
parser.add_argument('--out',type=Path,required=True)
args=parser.parse_args()
class ActCtx(c.Structure):
    _fields_=[('cbSize',w.ULONG),('dwFlags',w.DWORD),('lpSource',w.LPCWSTR),('wProcessorArchitecture',w.WORD),('wLangId',w.WORD),('lpAssemblyDirectory',w.LPCWSTR),('lpResourceName',c.c_void_p),('lpApplicationName',w.LPCWSTR),('hModule',w.HMODULE)]
class Metadata(c.Structure):
    _fields_=[('information',c.c_void_p),('sectionBase',c.c_void_p),('sectionLength',w.ULONG),('globalBase',c.c_void_p),('globalLength',w.ULONG)]
class Section(c.Structure):
    _fields_=[('cbSize',w.ULONG),('version',w.ULONG),('data',c.c_void_p),('length',w.ULONG),('globalData',c.c_void_p),('globalLength',w.ULONG),('base',c.c_void_p),('totalLength',w.ULONG),('context',w.HANDLE),('roster',w.ULONG),('flags',w.ULONG),('metadata',Metadata)]
kernel=c.WinDLL('kernel32',use_last_error=True)
kernel.CreateActCtxW.argtypes=[c.POINTER(ActCtx)];kernel.CreateActCtxW.restype=w.HANDLE
kernel.ActivateActCtx.argtypes=[w.HANDLE,c.POINTER(c.c_size_t)];kernel.ActivateActCtx.restype=w.BOOL
kernel.DeactivateActCtx.argtypes=[w.DWORD,c.c_size_t]
kernel.ReleaseActCtx.argtypes=[w.HANDLE]
kernel.FindActCtxSectionGuid.argtypes=[w.DWORD,c.c_void_p,w.ULONG,c.c_void_p,c.POINTER(Section)];kernel.FindActCtxSectionGuid.restype=w.BOOL
source=str((root/args.runtime/'iexplore.exe').resolve())
context=ActCtx();context.cbSize=c.sizeof(context);context.dwFlags=0x8;context.lpSource=source;context.lpResourceName=1
handle=kernel.CreateActCtxW(c.byref(context));assert handle!=w.HANDLE(-1).value,c.get_last_error()
cookie=c.c_size_t();assert kernel.ActivateActCtx(handle,c.byref(cookie)),c.get_last_error()
rows=[]
try:
    for row in json.loads((root/'reports/ie9-stability/proxy-audit.json').read_text())['missing']:
        guid=(c.c_ubyte*16).from_buffer_copy(uuid.UUID(row['iid'].strip('{}')).bytes_le)
        section=Section();section.cbSize=c.sizeof(section)
        found=bool(kernel.FindActCtxSectionGuid(0,None,5,c.byref(guid),c.byref(section)))
        rows.append({'iid':row['iid'],'name':row['name'],'private_activation_record':found})
finally:kernel.DeactivateActCtx(0,cookie.value);kernel.ReleaseActCtx(handle)
result={'runtime':str(args.runtime),'checked':len(rows),'private_records':sum(r['private_activation_record'] for r in rows),'interfaces':rows}
(root/args.out).write_text(json.dumps(result,indent=2));print(result['private_records'],'of',len(rows),'previously missing interfaces have private Windows activation records')
raise SystemExit(0 if all(r['private_activation_record'] for r in rows) else 1)
