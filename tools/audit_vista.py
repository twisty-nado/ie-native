"""Record the native build target. This is not an actual Vista runtime test."""
import hashlib
import json
from pathlib import Path
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
report = {'toolset': 'MSVC 19.16 / v141', 'target': 'Windows Vista SP2 x86',
          'runtime_tested_on_vista': False, 'runtime_tested_on': 'Windows 10 Pro x64 19044', 'files': []}
for path in sorted((root / 'build/Release').iterdir()):
    if path.suffix.lower() not in ('.exe', '.dll'):
        continue
    pe = PE(path)
    optional = pe.dirs - 96
    os_version = [pe.u16(optional + 40), pe.u16(optional + 42)]
    subsystem = [pe.u16(optional + 48), pe.u16(optional + 50)]
    if pe.machine != 0x14c or os_version > [6, 0] or subsystem > [6, 0]:
        raise RuntimeError(f'{path.name} exceeds the Vista x86 target')
    report['files'].append({'file': path.name, 'sha256': hashlib.sha256(pe.data).hexdigest(),
                            'machine': hex(pe.machine), 'os_version': os_version,
                            'subsystem_version': subsystem, 'imports': pe.imports()})
(root / 'reports/vista-build-audit.json').write_text(json.dumps(report, indent=2))
print(len(report['files']), 'native binaries have x86 / OS 6.0 / subsystem 6.0 headers; Vista runtime untested')
