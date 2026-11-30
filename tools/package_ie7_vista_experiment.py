"""Package the opt-in IE7 Vista experiment beside the unchanged r13 browsers."""
from pathlib import Path
import hashlib
import json
import shutil
import zipfile
from pe_audit import PE

root=Path(__file__).resolve().parents[1]
base=root/'dist/IENative-Vista-IE9-Test-20261129-r13'
name='IENative-IE7-Vista-Experiment-20261129-r18'
release=root/'dist'/name
if release.exists() or release.with_suffix('.zip').exists():
    raise RuntimeError('Refusing to replace an existing experiment')
shutil.copytree(base,release)
experimental=release/'runtime/ie7-private-vista-experiment'
shutil.copytree(root/'runtime/ie7-private-native-layer-16',experimental,
                ignore=shutil.ignore_patterns('*.log','*.dmp','diagnostics'))
for filename in ('k7rnel32.dll','u7theme.dll'):
    source=root/'build-recovery-20261129/bin'/filename
    pe=PE(source);opt=pe.dirs-96
    assert pe.machine==0x14c and [pe.u16(opt+40),pe.u16(opt+42)]<=[6,0]
    assert [pe.u16(opt+48),pe.u16(opt+50)]<=[6,0]
    shutil.copy2(source,experimental/filename)
instructions='''IE7 VISTA SPOOF EXPERIMENT r18
=============================
Normal IENative.exe and its IE6/7/8/9 runtimes are byte-for-byte r13.
IE8 was confirmed working by the user. Its files are unchanged here.

Start-IE7-Vista-experiment.cmd opens a SEPARATE IE7 runtime at about:blank.
Only this process receives the IE_NATIVE_IE7_VISTA=1 opt-in. On Windows 8+
its private version APIs report Vista SP2 (6.0.6002) and its original
composition response is retained. Native address/search painting remains;
opaque child surfaces repair legacy GDI alpha without forcing classic themes.
On real Vista the experiment switch has no effect. Existing Vista fixes and
the explicit XP fallback take precedence. No registry/system files change.

KNOWN FAILURE: DO NOT TREAT THIS AS A NAVIGATION FIX.
about:blank starts and focus/unfocus/inactive address paint checks pass at
900 and 1400 pixels. Both visible and inactive-desktop local HTTP launches
exit before displaying the page. The debugger records COM class
{300165D9-44B1-4C7A-AD58-4A9E7200E2E8}, IID
{1AC7516E-E6BB-4A69-B63F-E841904DC5A6}, context 0x40004,
returning 0x80040154 (class not registered), followed by exit code zero.
The XP fallback loads the same local fixture successfully. Full Vista
spoofing therefore activates an unsupported dependency on this Windows 10
host. Original toolbar appearance and OpenGlass effects still need visual
comparison; a passing paint check does not establish correct glass.

Close the experimental window and run IENative.exe for the unchanged r13
browsers. IE9 remains experimental; its browsing/refresh close is unresolved.
'''
(release/'IE7-VISTA-EXPERIMENT.txt').write_text(instructions,encoding='ascii')
(release/'Start-IE7-Vista-experiment.cmd').write_text(
    '@echo off\nsetlocal\ncd /d "%~dp0"\nset "IE_NATIVE_IE7_VISTA=1"\n'
    'set "IE_NATIVE_FORCE_XP="\nstart "" "%~dp0runtime\\ie7-private-vista-experiment\\iexplore.exe" -new about:blank\n',encoding='ascii')
preserved=[]
for folder in ('ie6-private','ie7-private','ie8-private','ie9-private'):
    count=0
    for source in (base/'runtime'/folder).rglob('*'):
        if source.is_file():
            assert source.read_bytes()==(release/source.relative_to(base)).read_bytes()
            count+=1
    preserved.append({'runtime':folder,'files_unchanged':count})
(release/'reports/ie7-vista-preservation.json').write_text(json.dumps(preserved,indent=2))
manifest=json.loads((base/'package-manifest.json').read_text())
manifest['experiment']='Opt-in IE7 Vista spoof; normal runtimes unchanged from r13'
manifest['files']=[]
for path in sorted(release.rglob('*')):
    if path.is_file() and path.name!='package-manifest.json':
        manifest['files'].append({'file':str(path.relative_to(release)),
            'size':path.stat().st_size,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
archive=release.with_suffix('.zip')
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for path in sorted(release.rglob('*')):
        if path.is_file():z.write(path,str(Path(name)/path.relative_to(release)))
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
print(json.dumps({'zip':str(archive),'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),
                  'bytes':archive.stat().st_size,'preservation':preserved},indent=2))
