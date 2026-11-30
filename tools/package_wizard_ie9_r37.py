"""Preserve r36 and package the IE9 diagnostic-callback lifetime repair."""
from pathlib import Path
import hashlib,json,shutil,zipfile
from pe_audit import PE

root=Path(__file__).resolve().parents[1]
base=root/'dist/IENative-Wizard-IE9-Test-20261129-r36'
name='IENative-Wizard-IE9-Test-20261130-r37';release=root/'dist'/name;archive=release.with_suffix('.zip')
if release.exists() or archive.exists():raise RuntimeError('Package exists')
shutil.copytree(base,release)
shutil.copy2(root/'build-recovery-20261129/bin/a9vapi32.dll',release/'runtime/ie9-private/a9vapi32.dll')
readme=release/'READ-ME-FIRST.txt'
readme.write_text(readme.read_text().replace('IE Native r36','IE Native r37')+'''
r37 callback lifetime repair
----------------------------
The private IE9 diagnostic helper now remains loaded for the process lifetime
once its exception callback is registered. This prevents Windows from calling
an unloaded diagnostic callback. A synthetic unload-attempt test verifies
residency, eight distinct unknown-address minidumps, deduplication and normal
exception propagation. This repair is not proof that the reported browsing
close had this cause. No original browser engine instructions change.
''',encoding='ascii')
changed=[str(p.relative_to(base)) for p in base.rglob('*') if p.is_file() and p.name!='package-manifest.json' and p.read_bytes()!=(release/p.relative_to(base)).read_bytes()]
assert set(changed)=={'READ-ME-FIRST.txt','runtime\\ie9-private\\a9vapi32.dll'},changed
pe=PE(release/'runtime/ie9-private/a9vapi32.dll');opt=pe.dirs-96
assert pe.machine==0x14c and [pe.u16(opt+40),pe.u16(opt+42)]<=[6,0] and [pe.u16(opt+48),pe.u16(opt+50)]<=[6,0]
(release/'reports/r37-preservation.json').write_text(json.dumps({'base':base.name,'changed_existing_files':changed,'original_engines_unchanged':True,'ie7_both_options_ie8_vista_paths_unchanged':True},indent=2))
manifest=json.loads((base/'package-manifest.json').read_text());manifest['experiment']='Two wizard IE7 choices; IE9 bounded passive diagnostics and pinned callback helper'
manifest['files']=[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and all(p.startswith(name+'/') for p in z.namelist())
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest()},indent=2))
