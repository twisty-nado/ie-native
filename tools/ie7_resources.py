"""Extract original icon resources as data, bypassing host resource redirects."""
import struct
from pathlib import Path
from pe_audit import PE

def icon(source, group):
    pe = PE(source)
    directory = pe.offset(pe.u32(pe.dirs + 16))
    def entries(offset):
        offset += directory
        count = pe.u16(offset + 12) + pe.u16(offset + 14)
        return dict(struct.unpack_from('<II', pe.data, offset + 16 + i * 8) for i in range(count))
    def resource(kind, name):
        kinds = entries(0)
        names = entries(kinds[kind] & 0x7fffffff)
        languages = entries(names[name] & 0x7fffffff)
        data = directory + next(iter(languages.values()))
        rva, size = struct.unpack_from('<II', pe.data, data)
        offset = pe.offset(rva)
        return pe.data[offset:offset + size]
    group_data = resource(14, group)
    reserved, kind, count = struct.unpack_from('<HHH', group_data)
    records, payload = [], bytearray()
    for i in range(count):
        row = group_data[6 + 14 * i:6 + 14 * (i + 1)]
        identifier = struct.unpack_from('<H', row, 12)[0]
        data = resource(3, identifier)
        records.append(row[:8] + struct.pack('<II', len(data), 6 + 16 * count + len(payload)))
        payload.extend(data)
    return struct.pack('<HHH', reserved, kind, count) + b''.join(records) + payload

if __name__ == '__main__':
    import sys
    Path(sys.argv[3]).write_bytes(icon(sys.argv[1], int(sys.argv[2])))
