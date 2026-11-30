"""Write a PE export-forwarder section into our own compiled compatibility DLL.

Explicit export metadata preserves Microsoft's original ordinal tables, including
ordinal-only exports, without relying on import-library linker alias behavior.
"""
import json
import struct
import sys
from pathlib import Path
from pe_audit import PE

path = Path(sys.argv[1])
spec = json.loads(Path(sys.argv[2]).read_text())
pe = PE(path)
data = bytearray(pe.data)
nt = pe.u32(0x3c)
optional = nt + 24
section_count = pe.u16(nt + 6)
table = optional + pe.u16(nt + 20)
if any(data[table + i * 40:table + i * 40 + 8].rstrip(b'\0') == b'.i6exp' for i in range(section_count)):
    print('Exports already generated:', path.name)
    sys.exit(0)
file_align = pe.u32(optional + 36)
section_align = pe.u32(optional + 32)
align = lambda n, a: (n + a - 1) // a * a

existing = {}
old = pe.offset(pe.u32(pe.dirs))
_, count, names, functions, nameptr, ordptr = struct.unpack_from('<6I', data, old + 16)
for i in range(names):
    name = pe.string(pe.u32(pe.offset(nameptr) + i * 4))
    index = pe.u16(pe.offset(ordptr) + i * 2)
    existing[name] = pe.u32(pe.offset(functions) + index * 4)

first_raw = min(raw for _, _, raw in pe.sections if raw)
if table + (section_count + 1) * 40 > first_raw:
    raise RuntimeError('No PE header room for generated export section')
virtual = align(max(rva + size for rva, size, _ in pe.sections), section_align)
raw = align(len(data), file_align)
base = min(row['ordinal'] for row in spec['exports'])
count = max(row['ordinal'] for row in spec['exports']) - base + 1
labels = sorted((name, row['ordinal']) for row in spec['exports'] for name in row['names'])
blob = bytearray(40 + count * 4 + len(labels) * 6)
functions_offset = 40
names_offset = functions_offset + count * 4
ordinals_offset = names_offset + len(labels) * 4

def string(value):
    result = virtual + len(blob)
    blob.extend(value.encode('ascii') + b'\0')
    return result

library_name = string(spec['library'] + '.dll')
for row in spec['exports']:
    target = row['target']
    if target.startswith(('_Compat', '_IE9')):
        rva = existing.get(target)
        if rva is None:
            rva = existing.get(target.lstrip('_'))
        if rva is None:
            raise RuntimeError(f'Wrapper not exported: {target}; available={list(existing)}')
    else:
        rva = string(target)
    struct.pack_into('<I', blob, functions_offset + (row['ordinal'] - base) * 4, rva)
for i, (name, ordinal) in enumerate(labels):
    struct.pack_into('<I', blob, names_offset + i * 4, string(name))
    struct.pack_into('<H', blob, ordinals_offset + i * 2, ordinal - base)
struct.pack_into('<IIHHIIIIIII', blob, 0, 0, 0, 0, 0, library_name, base, count, len(labels),
                 virtual + functions_offset, virtual + names_offset, virtual + ordinals_offset)
size = len(blob)
raw_size = align(size, file_align)
data.extend(b'\0' * (raw - len(data)))
data.extend(blob)
data.extend(b'\0' * (raw_size - size))
struct.pack_into('<8sIIIIIIHHI', data, table + section_count * 40, b'.i6exp\0\0', size, virtual, raw_size, raw, 0, 0, 0, 0, 0x40000040)
struct.pack_into('<H', data, nt + 6, section_count + 1)
struct.pack_into('<I', data, optional + 56, align(virtual + size, section_align))
struct.pack_into('<II', data, pe.dirs, virtual, size)
struct.pack_into('<I', data, optional + 64, 0)  # checksum is optional for these user DLLs
path.write_bytes(data)
print('Generated exports:', path.name, count, 'ordinals')
