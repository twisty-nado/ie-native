"""Finalize the new staged wizard/IE9 package without replacing an old ZIP."""
from pathlib import Path
import hashlib,json,zipfile
from pe_audit import PE

root=Path(__file__).resolve().parents[1];name='IENative-Wizard-IE9-Test-20261129-r36'
release=root/'dist'/name;base=root/'dist/IENative-IE7-Native-Theme-Test-20261129-r35'
archive=release.with_suffix('.zip')
if not release.exists() or archive.exists():raise RuntimeError('Requires a fresh staged r36 folder and no existing ZIP')
instructions='''IE Native r36 - wizard choices and IE9 diagnostics
=================================================
Extract the ENTIRE ZIP into a new writable folder. Open IENative.exe.
Choose Internet Explorer 7 to see two launch options:
  Run Internet Explorer 7 - the preserved standard compatibility option.
  Run IE7 with Vista interface - the separate r35 native-themed option.
The second option is enabled on Windows 8+ when its runtime is included.
It uses Protected Mode OFF, as the r35 test did. Real Vista keeps the standard
native path and its confirmed glass/Back/address fixes. Both browser options
stay open until you close their windows; closing the wizard does not stop them.

IE9 is still experimental. Its original interface, engine and private COM
mappings are preserved. A new passive recorder saves up to eight distinct
access-violation observations per process, including unknown instruction
addresses, under runtime/ie9-private/diagnostics. These first-chance dumps can
include handled faults and do not by themselves prove a fatal crash. The
recorder never suppresses exceptions. Dump creation has a basic-format fallback
for older DbgHelp versions; no debugger or global registry setup is required.

The newest Windows crash record was an unknown-module access violation that
the previous engine-module-only filter could miss. No surviving Windows dump
was found. Additional local saved-site tests passed root refreshes, iframe
navigation/resize, tabs, and refresh cancellation during incomplete responses.
The reported real browsing close has NOT been reproduced or claimed fixed.
If IE9 closes again, retain its diagnostics folder and reports/.

IE6/7/8 original runtimes and the separate IE7 native-theme runtime are unchanged
from r35. IE9 changes only its app-local diagnostic/read-override helper;
original browser/engine binaries are unchanged. No host monitoring, glass-tool
settings, system DLLs or global COM registrations were changed.
Vista remains the minimum target. A new Vista IE9 run is still needed and may
require Vista's original Platform Update. Keep the earlier r35/r32/r4 builds.
'''
with (release/'READ-ME-FIRST.txt').open('r+',encoding='ascii') as f:
    previous=f.read();f.seek(0);f.write(instructions+'\nEarlier local-test instructions\n------------------------------\n'+previous);f.truncate()
readme=release/'IE7-VISTA-UI-READ-ME.txt'
readme.write_text('Wizard entry: open IENative.exe, choose Internet Explorer 7, then\nRun IE7 with Vista interface. The first Run option keeps standard IE7.\n\n'+readme.read_text(),encoding='ascii')
changed=[]
for p in base.rglob('*'):
    if p.is_file() and p.name!='package-manifest.json' and p.read_bytes()!=(release/p.relative_to(base)).read_bytes():changed.append(str(p.relative_to(base)))
allowed={'IENative.exe','IENormalTest.exe','runtime\\ie9-private\\a9vapi32.dll','READ-ME-FIRST.txt','IE7-VISTA-UI-READ-ME.txt'}
assert set(changed)==allowed,changed
for binary_name in ('IENative.exe','IENormalTest.exe','runtime/ie9-private/a9vapi32.dll'):
    pe=PE(release/binary_name);opt=pe.dirs-96
    assert pe.machine==0x14c and [pe.u16(opt+40),pe.u16(opt+42)]<=[6,0] and [pe.u16(opt+48),pe.u16(opt+50)]<=[6,0]
(release/'reports/r36-preservation.json').write_text(json.dumps({'base':base.name,'changed_existing_files':changed,'original_browser_engines_unchanged':True,'ie7_options_and_ie8_unchanged':True},indent=2))
manifest=json.loads((base/'package-manifest.json').read_text());manifest['experiment']='Wizard retains standard IE7 plus native-themed second option; IE9 diagnostic follow-up'
manifest['files']=[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
    assert all(path.startswith(name+'/') for path in z.namelist())
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest()},indent=2))
