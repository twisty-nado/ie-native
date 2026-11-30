"""Read Microsoft public symbols as data; never execute the historical DLL."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import shutil
import sys

root=Path(__file__).resolve().parents[1]
version=7 if '--version=7' in sys.argv else 8
sys.argv=[a for a in sys.argv if not a.startswith('--version=')]
symbols=root/f'downloads/ie{version}-symbols'
symbols.mkdir(exist_ok=True)
shutil.copy2(root/f'downloads/ieframe{version}.pdb',symbols/'ieframe.pdb')
dbg=c.WinDLL('dbghelp',use_last_error=True)
process=w.HANDLE(-1)
dbg.SymInitializeW.argtypes=[w.HANDLE,w.LPCWSTR,w.BOOL]
dbg.SymLoadModuleExW.argtypes=[w.HANDLE,w.HANDLE,w.LPCWSTR,w.LPCWSTR,c.c_uint64,w.DWORD,c.c_void_p,w.DWORD]
dbg.SymLoadModuleExW.restype=c.c_uint64
dbg.SymFromAddr.argtypes=[w.HANDLE,c.c_uint64,c.POINTER(c.c_uint64),c.c_void_p]
assert dbg.SymInitializeW(process,str(symbols),False)
dbg.SymSetOptions(0x12)
base=dbg.SymLoadModuleExW(process,None,str(root/f'runtime/ie{version}/ieframe.dll'),None,0x10000000,0,None,0)
assert base,c.get_last_error()
class Symbol(c.Structure):
    _fields_=[('size',w.ULONG),('type',w.ULONG),('reserved',c.c_uint64*2),('index',w.ULONG),('symbol_size',w.ULONG),('module',c.c_uint64),('flags',w.ULONG),('value',c.c_uint64),('address',c.c_uint64),('register',w.ULONG),('scope',w.ULONG),('tag',w.ULONG),('length',w.ULONG),('max_length',w.ULONG),('name',c.c_char*1024)]
for arg in sys.argv[1:]:
    if arg.startswith('--find='):
        callback_type=c.WINFUNCTYPE(w.BOOL,c.POINTER(Symbol),w.ULONG,c.c_void_p)
        def found(info,size,context):
            symbol=info.contents
            name=c.string_at(c.addressof(symbol)+Symbol.name.offset,symbol.length).decode(errors='replace')
            print(hex(symbol.address-base),name)
            return True
        callback=callback_type(found)
        dbg.SymEnumSymbols.argtypes=[w.HANDLE,c.c_uint64,c.c_char_p,callback_type,c.c_void_p]
        dbg.SymEnumSymbols(process,base,arg[7:].encode(),callback,None)
        continue
    rva=int(arg,16);symbol=Symbol();symbol.size=88;symbol.max_length=1024;offset=c.c_uint64()
    if dbg.SymFromAddr(process,base+rva,c.byref(offset),c.byref(symbol)):
        print(hex(rva),symbol.name.decode(errors='replace'),'+',hex(offset.value),'start',hex(symbol.address-base))
    else:print(hex(rva),'error',c.get_last_error())
