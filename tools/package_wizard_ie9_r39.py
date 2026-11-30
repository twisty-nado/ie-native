"""Preserve r37/r38 and repair the diagnostic callback's oversized stack frame."""
from pathlib import Path
import hashlib, json, shutil, zipfile
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
base = root / 'dist/IENative-Wizard-IE9-Test-20261130-r38'
name = 'IENative-Wizard-IE9-Test-20261130-r39'
release = root / 'dist' / name
archive = release.with_suffix('.zip')
if release.exists() or archive.exists(): raise RuntimeError('Package already exists')
shutil.copytree(base, release)
shutil.copy2(root / 'build-recovery-20261129/bin/a9vapi32.dll', release / 'runtime/ie9-private/a9vapi32.dll')
pe = PE(release / 'runtime/ie9-private/a9vapi32.dll')
opt = pe.dirs - 96
assert pe.machine == 0x14c and (pe.u16(opt+40), pe.u16(opt+42)) <= (6, 0) and (pe.u16(opt+48), pe.u16(opt+50)) <= (6, 0)
readme = release / 'READ-ME-FIRST.txt'
readme.write_text(readme.read_text().replace('IE Native r38', 'IE Native r39') + '''
r39 IE9 diagnostic stack repair
-------------------------------
Download testing exposed a startup access violation in our diagnostic helper.
Its callback reserved 128 KiB of stack even for exceptions it does not record.
Moving its locked scratch buffers to static storage fixes the controlled
64 KiB-thread reproducer. Exception propagation, eight-dump bound and helper
pinning are preserved. This is not proof that every earlier IE9 close is fixed.
Original browser/engine binaries and all IE6/7/8 paths remain unchanged.
''', encoding='ascii')
download_readme = release / 'IE9-DOWNLOADS-READ-ME.txt'
text = download_readme.read_text().replace('IE9 downloads - r38', 'IE9 downloads - r39')
text = text.replace('No browser/engine or launcher changes from r37.', 'Original browser/engine and launcher unchanged from r37; see helper repair below.')
text = text.replace('No runtime\ndownload defect was reproduced, and no engine patch was necessary.', 'No native\ndownload defect was reproduced. A startup fault in our diagnostic helper was\nreproduced separately: its 128 KiB stack frame faulted before filtering the\nexception. Locked static scratch buffers fix the controlled small-stack test.\nNo original browser/engine patch was necessary.')
text = text.replace('r37 remains the stable browser checkpoint. IE6, both IE7 options, IE8, IE9,\nthe wizard, and Vista fixes are byte-identical.', 'r37 remains the stable browser checkpoint. IE6, both IE7 options, IE8, the\nwizard, Vista fixes and original IE9 browser/engine files are byte-identical.\nOnly our IE9 diagnostic helper changes in the runtime.')
download_readme.write_text(text, encoding='ascii')
cmd = release / 'Run-IE9-download-checks.cmd'
cmd.write_text(cmd.read_text().replace('ie9-downloads-r38-', 'ie9-downloads-r39-'), encoding='ascii')
changed = [str(p.relative_to(base)) for p in base.rglob('*') if p.is_file() and p.name != 'package-manifest.json' and p.read_bytes() != (release / p.relative_to(base)).read_bytes()]
assert set(changed) == {'READ-ME-FIRST.txt', 'IE9-DOWNLOADS-READ-ME.txt', 'Run-IE9-download-checks.cmd', 'runtime\\ie9-private\\a9vapi32.dll'}, changed
stable = root / 'dist/IENative-Wizard-IE9-Test-20261130-r37'
runtime_changes = [str(p.relative_to(stable)) for p in (stable / 'runtime').rglob('*') if p.is_file() and p.read_bytes() != (release / p.relative_to(stable)).read_bytes()]
assert runtime_changes == ['runtime\\ie9-private\\a9vapi32.dll'], runtime_changes
assert (stable / 'IENative.exe').read_bytes() == (release / 'IENative.exe').read_bytes()
(release / 'reports/r39-preservation.json').write_text(json.dumps({'stable': stable.name, 'changed_runtime_files': runtime_changes, 'all_original_browser_engines_unchanged': True, 'ie6_ie8_both_ie7_options_and_launcher_unchanged': True, 'r37_zip_sha256': hashlib.sha256(stable.with_suffix('.zip').read_bytes()).hexdigest()}, indent=2))
manifest = json.loads((base / 'package-manifest.json').read_text())
manifest['experiment'] = 'Native IE9 download checks; diagnostic stack-frame repair; preserved r37 originals'
manifest['files'] = [{'file': str(p.relative_to(release)), 'size': p.stat().st_size, 'sha256': hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name != 'package-manifest.json']
(release / 'package-manifest.json').write_text(json.dumps(manifest, indent=2))
with zipfile.ZipFile(archive, 'x', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file(): z.write(p, str(Path(name) / p.relative_to(release)))
with zipfile.ZipFile(archive) as z: assert z.testzip() is None
print(json.dumps({'zip': str(archive), 'bytes': archive.stat().st_size, 'sha256': hashlib.sha256(archive.read_bytes()).hexdigest()}, indent=2))
