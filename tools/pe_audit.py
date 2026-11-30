"""Read PE32/PE32+ imports and exports without loading or executing a DLL.

Resolution is a static comparison, not a simulation of KnownDLLs, SxS or COM.
The debugger trace is authoritative for which modules actually load.
"""
import argparse
import hashlib
import json
import os
import struct
from pathlib import Path


class PE:
    def __init__(self, path):
        self.path = Path(path)
        self.data = self.path.read_bytes()
        if self.data[:2] != b'MZ':
            raise ValueError('Not a DOS/PE image')
        pe = self.u32(0x3c)
        if self.data[pe:pe + 4] != b'PE\0\0':
            raise ValueError('Missing PE signature')
        self.machine, count = struct.unpack_from('<HH', self.data, pe + 4)
        opt = pe + 24
        magic = self.u16(opt)
        if magic not in (0x10b, 0x20b):
            raise ValueError('Unsupported optional header')
        self.width = 4 if magic == 0x10b else 8
        self.dirs = opt + (96 if self.width == 4 else 112)
        sec = opt + self.u16(pe + 20)
        self.sections = []
        for i in range(count):
            size, rva, rawsize, raw = struct.unpack_from('<IIII', self.data, sec + i * 40 + 8)
            self.sections.append((rva, max(size, rawsize), raw))

    def u16(self, off):
        return struct.unpack_from('<H', self.data, off)[0]

    def u32(self, off):
        return struct.unpack_from('<I', self.data, off)[0]

    def offset(self, rva):
        for start, size, raw in self.sections:
            if start <= rva < start + size:
                return raw + rva - start
        if rva < len(self.data):
            return rva
        raise ValueError(f'Unmapped RVA {rva:x}')

    def string(self, rva):
        off = self.offset(rva)
        return self.data[off:self.data.index(b'\0', off)].decode('ascii', errors='replace')

    def imports(self):
        rva = self.u32(self.dirs + 8)
        if not rva:
            return {}
        off = self.offset(rva)
        result = {}
        while any(self.data[off:off + 20]):
            lookup, _, _, name, first = struct.unpack_from('<IIIII', self.data, off)
            dll = self.string(name).lower()
            thunk = self.offset(lookup or first)
            symbols = []
            while True:
                value = struct.unpack_from('<I' if self.width == 4 else '<Q', self.data, thunk)[0]
                if not value:
                    break
                symbols.append(f'#{value & 0xffff}' if value & (1 << (self.width * 8 - 1)) else self.string(value + 2))
                thunk += self.width
            result[dll] = symbols
            off += 20
        return result

    def exports(self):
        rva, size = struct.unpack_from('<II', self.data, self.dirs)
        if not rva:
            return {}
        off = self.offset(rva)
        base, count, names, functions, nameptr, ordptr = struct.unpack_from('<IIIIII', self.data, off + 16)
        result = {}
        for i in range(count):
            target = self.u32(self.offset(functions) + i * 4)
            if target:
                result[f'#{base + i}'] = self.string(target) if rva <= target < rva + size else True
        for i in range(names):
            name = self.string(self.u32(self.offset(nameptr) + i * 4))
            ordinal = self.u16(self.offset(ordptr) + i * 2)
            result[name] = result.get(f'#{base + ordinal}', False)
        return result


def audit(folder):
    system = Path(os.environ.get('WINDIR', r'C:\Windows')) / 'SysWOW64'
    cache = {}
    rows = []
    local = {p.name.lower(): p for p in folder.iterdir() if p.is_file()}
    for path in sorted(folder.iterdir()):
        if path.suffix.lower() not in ('.dll', '.exe', '.ocx', '.cpl'):
            continue
        pe = PE(path)
        dependencies = []
        for dll, symbols in pe.imports().items():
            candidates = []
            for source, target in [('private', local.get(dll)), ('system32bit', system / dll)]:
                if target and target.exists():
                    key = str(target)
                    if key not in cache:
                        cache[key] = PE(target).exports()
                    exports = cache[key]
                    candidates.append({'source': source, 'path': key,
                                       'missing': [s for s in symbols if not exports.get(s)],
                                       'forwarders': {s: exports[s] for s in symbols if isinstance(exports.get(s), str)}})
            dependencies.append({'dll': dll, 'symbols': symbols, 'candidates': candidates})
        rows.append({'file': path.name, 'machine': hex(pe.machine),
                     'sha256': hashlib.sha256(pe.data).hexdigest(), 'imports': dependencies})
    return {'note': 'Static candidates only; KnownDLLs/SxS/forwarders/delay imports/COM require runtime tracing.', 'files': rows}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    args.out.write_text(json.dumps(audit(args.folder), indent=2), encoding='utf-8')
    print(args.out)
