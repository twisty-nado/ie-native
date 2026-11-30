"""Resolve IE9 RVAs using matching Microsoft public symbols, without executing IE."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import argparse

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('module',choices=('mshtml','ieframe'))
parser.add_argument('rvas',nargs='+')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
dbg=c.WinDLL('dbghelp',use_last_error=True);process=w.HANDLE(-1)
dbg.SymInitializeW.argtypes=[w.HANDLE,w.LPCWSTR,w.BOOL]
dbg.SymLoadModuleExW.argtypes=[w.HANDLE,w.HANDLE,w.LPCWSTR,w.LPCWSTR,c.c_uint64,w.DWORD,c.c_void_p,w.DWORD]
dbg.SymLoadModuleExW.restype=c.c_uint64
dbg.SymFromAddr.argtypes=[w.HANDLE,c.c_uint64,c.POINTER(c.c_uint64),c.c_void_p]
assert dbg.SymInitializeW(process,str(root/'downloads/ie9-symbols'),False)
dbg.SymSetOptions(0x12)
base=dbg.SymLoadModuleExW(process,None,str(root/'runtime/ie9'/(args.module+'.dll')),None,0x10000000,0,None,0)
assert base,c.get_last_error()
class Symbol(c.Structure):
 _fields_=[('size',w.ULONG),('type',w.ULONG),('reserved',c.c_uint64*2),('index',w.ULONG),('symbol_size',w.ULONG),('module',c.c_uint64),('flags',w.ULONG),('value',c.c_uint64),('address',c.c_uint64),('register',w.ULONG),('scope',w.ULONG),('tag',w.ULONG),('length',w.ULONG),('max_length',w.ULONG),('name',c.c_char*1024)]
for arg in args.rvas:
 rva=int(arg,16);symbol=Symbol();symbol.size=88;symbol.max_length=1024;offset=c.c_uint64()
 if dbg.SymFromAddr(process,base+rva,c.byref(offset),c.byref(symbol)):
  print(hex(rva),symbol.name.decode(errors='replace'),'+',hex(offset.value),'start',hex(symbol.address-base))
 else: print(hex(rva),'error',c.get_last_error())
