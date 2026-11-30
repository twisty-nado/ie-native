"""Create a native-themed IE7 comparison without changing the stable r32 build."""
from pathlib import Path
import hashlib,json,shutil,zipfile

root=Path(__file__).resolve().parents[1]
base=root/'dist/IENative-IE7-Vista-UI-Test-20261129-r32'
name='IENative-IE7-Native-Theme-Test-20261129-r35';release=root/'dist'/name
if release.exists() or release.with_suffix('.zip').exists():raise RuntimeError('Package exists')
shutil.copytree(base,release)
target=release/'runtime/ie7-private-vista-ui/u7theme.dll'
shutil.copy2(root/'runtime/ie7-private-vista-theme-34/u7theme.dll',target)
shutil.copy2(root/'build-recovery-20261129/bin/IENormalTest.exe',release/'IE7UIReadability.exe')
(release/'Check-IE7-Vista-UI-paint.cmd').write_text('@echo off\nsetlocal\ncd /d "%~dp0"\n'
    'set "IE_NATIVE_IE7_VISTA=1"\nset "IE_NATIVE_IE7_VISTA_UI_ONLY=1"\nset "IE_NATIVE_FORCE_XP="\n'
    'echo This opens and closes its own temporary IE7 test window.\n'
    'IE7UIReadability.exe "%~dp0runtime\\ie7-private-vista-ui\\iexplore.exe" "%~dp0reports\\ie7-native-theme-ui.txt" --visible --ui-checks\n'
    'echo Results are in reports.\npause\n',encoding='ascii')
readme=release/'IE7-VISTA-UI-READ-ME.txt'
readme.write_text(readme.read_text().replace('IE7 VISTA-UI TEST r32','IE7 NATIVE-THEME TEST r35')+'''
r35 native-theme correction
---------------------------
Run Start-IE7-Vista-UI.cmd, as before. The normal launcher is unchanged.
The private IE7 Vista-UI path now accepts native AddressBand/SearchBox themes
instead of forcing their XP fallback. It also explicitly extends the DWM
frame across the navigation row, while keeping native text fields opaque.
IE7's original themed controls draw the interface. No browser engine is
replaced. OpenGlass/DWMBlurGlass appearance still needs visual confirmation.
The r32 broker, process-privilege choice and original engine files remain.
All normal IE6/7/8/9 runtimes are byte-identical to r32. Real Vista still
uses normal IE7 through the entry script, preserving its confirmed fixes.
Check-IE7-Vista-UI-paint.cmd is a bounded UI/readability diagnostic, not a
normal launch. Keep r32 separately for the user's stable-build comparison.
''',encoding='ascii')
changed=[]
for source in base.rglob('*'):
    if source.is_file() and source.name!='package-manifest.json':
        destination=release/source.relative_to(base)
        if source.read_bytes()!=destination.read_bytes():changed.append(str(source.relative_to(base)))
assert set(changed)=={'runtime\\ie7-private-vista-ui\\u7theme.dll','IE7-VISTA-UI-READ-ME.txt'}
(release/'reports/ie7-native-theme-preservation.json').write_text(json.dumps({'base':base.name,'changed_existing_files':changed,'normal_runtimes_unchanged':True,'broker_and_original_engine_unchanged':True},indent=2))
manifest=json.loads((base/'package-manifest.json').read_text())
manifest['experiment']='Native-themed IE7 Vista UI; Protected Mode off on Windows 10; normal r32 runtimes preserved'
manifest['files']=[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
archive=release.with_suffix('.zip')
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'changed':changed},indent=2))
