"""Read original x86 MIDL proxy metadata as data, without self-registration."""
import re
import struct
import uuid
from pe_audit import PE

def read_proxy(path):
    pe=PE(path);base=pe.u32(pe.dirs-96+28)
    found=list(re.finditer(rb'\x8b\x45\x08\xc7\x00(.{4})\x8b\x45\x0c\xc7\x00(.{4})',pe.data,re.S))
    if len(found)!=1:raise RuntimeError('Unrecognized GetProxyDllInfo implementation')
    tables,factory=map(lambda b:struct.unpack('<I',b)[0],found[0].groups())
    def uint(address):return pe.u32(pe.offset(address-base))
    def guid(address):
        off=pe.offset(address-base)
        return '{'+str(uuid.UUID(bytes_le=pe.data[off:off+16])).upper()+'}'
    interfaces={}
    for index in range(128):
        table=uint(tables+index*4)
        if not table:break
        stubs,names=uint(table+4),uint(table+8);count=pe.u16(pe.offset(table-base)+20)
        if count>2048:raise RuntimeError('Invalid MIDL count')
        for item in range(count):
            stub=uint(stubs+item*4)
            interfaces[guid(uint(stub))]={'name':pe.string(uint(names+item*4)-base),'numMethods':uint(stub+8)}
    return guid(factory),interfaces
