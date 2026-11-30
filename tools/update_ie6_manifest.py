"""Apply the current private COM manifest without restaging working IE DLLs.

Keep a unique backup executable and record hashes. Only the private launcher
executable's resources change; original binaries under runtime/ie6 are untouched.
"""
import datetime
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from pe_audit import PE

root = Path(__file__).resolve().parents[1]
manifest = root / 'src/ie6-private.manifest'
exe = root / 'runtime/ie6-private/iexplore.exe'
stamp = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d-%H%M%S-%f')
backup = exe.with_name('iexplore.exe.before-recalc-' + stamp)
mt = sorted((Path(os.environ['ProgramFiles(x86)']) / 'Windows Kits/10/bin').glob(
    '*/x86/mt.exe'), reverse=True)[0]

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def code_digest(path):
    pe = PE(path)
    nt = pe.u32(0x3c)
    section = nt + 24 + pe.u16(nt + 20)
    blocks = []
    for index in range(pe.u16(nt + 6)):
        off = section + index * 40
        if pe.u32(off + 36) & 0x20000000:  # IMAGE_SCN_MEM_EXECUTE
            size, raw = pe.u32(off + 16), pe.u32(off + 20)
            blocks.append(pe.data[raw:raw+size])
    if not blocks:
        raise RuntimeError('Executable has no code sections')
    return hashlib.sha256(b''.join(blocks)).hexdigest()

handle, name = tempfile.mkstemp(prefix='ie6-manifest-', suffix='.exe', dir=exe.parent)
os.close(handle)
temporary = Path(name)
try:
    shutil.copy2(exe, temporary)
    before = digest(exe)
    code = code_digest(exe)
    subprocess.run([str(mt), '-nologo', '-manifest', str(manifest),
                    '-outputresource:' + str(temporary) + ';#1'], check=True)
    if code_digest(temporary) != code:
        raise RuntimeError('Manifest update changed executable code')
    after = digest(temporary)
    exe.rename(backup)
    try:
        temporary.rename(exe)
    except BaseException:
        backup.rename(exe)
        raise
    patch_report = root / 'reports/private-patches.json'
    rows = json.loads(patch_report.read_text())
    for row in rows:
        if row.get('file') == 'iexplore.exe':
            row['experiment_sha256'] = after
            row['embedded_manifest'] = 'src/ie6-private.manifest'
    patch_report.write_text(json.dumps(rows, indent=2), encoding='utf-8')
    record = {'backup': str(backup), 'before_sha256': before,
              'after_sha256': after, 'manifest_sha256': digest(manifest),
              'executable_code_sha256_unchanged': code}
    report = root / 'reports/refresh-fix' / ('manifest-update-' + stamp + '.json')
    report.parent.mkdir(exist_ok=True)
    report.write_text(json.dumps(record, indent=2))
    print(json.dumps(record, indent=2))
finally:
    if temporary.exists():
        temporary.unlink()
