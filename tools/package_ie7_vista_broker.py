"""Build a fresh portable IE7 Vista-UI comparison, preserving r13 runtimes."""
from pathlib import Path
import hashlib,json,shutil,zipfile

root=Path(__file__).resolve().parents[1]
name='IENative-IE7-Vista-UI-Test-20261129-r32'
base=root/'dist/IENative-Vista-IE9-Test-20261129-r13';release=root/'dist'/name
if release.exists() or release.with_suffix('.zip').exists():raise RuntimeError('Package already exists')
shutil.copytree(base,release)
shutil.copytree(root/'runtime/ie7-private-vista-broker-32',release/'runtime/ie7-private-vista-ui',ignore=shutil.ignore_patterns('*.log','*.dmp','diagnostics'))
shutil.copy2(root/'tests/ie7-functional.html',release/'tests/ie7-functional.html')
for source,target in [('IELocalServer.exe','IELocalServer7.exe'),('IEFunctionalTest.exe','IE7FunctionalTest.exe')]:
    shutil.copy2(root/'build-recovery-20261129/bin'/source,release/target)
(release/'Start-IE7-Vista-UI.cmd').write_text('@echo off\nsetlocal\ncd /d "%~dp0"\n'
    'ver | find "6.0." >nul\nif not errorlevel 1 goto nativeVista\n'
    'set "IE_NATIVE_IE7_VISTA=1"\nset "IE_NATIVE_IE7_VISTA_UI_ONLY=1"\nset "IE_NATIVE_FORCE_XP="\n'
    'start "" "%~dp0runtime\\ie7-private-vista-ui\\iexplore.exe" -new about:blank\nexit /b\n'
    ':nativeVista\nstart "" "%~dp0runtime\\ie7-private\\iexplore.exe" -new about:blank\n',encoding='ascii')
(release/'Start-IE7-local-pages.cmd').write_text('@echo off\ncd /d "%~dp0"\n"%~dp0IELocalServer7.exe" "%~dp0tests" 18087 7\n',encoding='ascii')
commands=['@echo off','setlocal','cd /d "%~dp0"','set "IE_NATIVE_IE7_VISTA=1"','set "IE_NATIVE_IE7_VISTA_UI_ONLY=1"','set "IE_NATIVE_FORCE_XP="','echo Start-IE7-local-pages.cmd must be running first.','set "failed=0"']
for scenario in ('navigation','tabs','refresh','download-cancel'):
    commands += ['IE7FunctionalTest.exe "%~dp0runtime\\ie7-private-vista-ui\\iexplore.exe" "%~dp0reports\\ie7-vista-'+scenario+'.txt" http://127.0.0.1:18087 '+scenario+' "%~dp0reports\\cancelled.bin" 100','if errorlevel 1 set "failed=1"']
commands+=['echo Completed. Failure flag: %failed%','pause','exit /b %failed%']
(release/'Run-IE7-Vista-UI-checks.cmd').write_text('\n'.join(commands)+'\n',encoding='ascii')
(release/'IE7-VISTA-UI-READ-ME.txt').write_text('''IE7 VISTA-UI TEST r32
====================
Extract the ENTIRE ZIP into a new writable folder.
Run Start-IE7-Vista-UI.cmd on Windows 10 to compare IE7's Vista version path.
IENative.exe still opens the unchanged r13 normal browsers.

IMPORTANT LIMIT: on Windows 10 this option uses Protected Mode OFF and the
normal process privileges already used by our XP compatibility path.
It reports Vista SP2 to IE7, preserves the original IE7 UI/Trident/JScript,
and does not force classic field themes. Actual OpenGlass appearance still
requires visual comparison; passing paint checks does not prove correct glass.

The missing user-broker COM class is now implemented by original Microsoft
IEUser.exe, staged privately. Its two required native RPC interfaces come
from the matching Vista ActiveX proxy. Their private activation mappings and
per-browser broker identity need no registry/system changes. Broker methods
are original Microsoft implementations, with no fabricated success stubs.

Full Vista protected-mode process switching remains incompatible on the test
Windows 10 host: the private low-process child fails USER32 initialization
(0xc0000142). The UI-only switch avoids that handoff. Do not interpret this
build as restored Protected Mode support on Windows 10.

Real Vista: the entry script uses unchanged normal IE7, retaining the confirmed
Vista glass and Back/address fixes and its native behavior. No new Vista test
is claimed. IE8 and IE9 runtimes are byte-identical to r13. IE9 remains
experimental; its intermittent browsing/refresh close is not resolved here.

Local testing: run Start-IE7-local-pages.cmd and keep it open. In the Vista-UI
IE7 window, visit http://127.0.0.1:18087/page-a.html, navigate, refresh, and use
tabs. Run-IE7-Vista-UI-checks.cmd runs bounded local background checks for
navigation, three tabs, 100 refreshes and download cancellation. It does not
verify a real Save dialog. Return reports/ with any failures.
''',encoding='ascii')
preserved=[]
for folder in ('ie6-private','ie7-private','ie8-private','ie9-private'):
    files=[p for p in (base/'runtime'/folder).rglob('*') if p.is_file()]
    assert all(p.read_bytes()==(release/p.relative_to(base)).read_bytes() for p in files)
    preserved.append({'runtime':folder,'files_unchanged':len(files)})
assert (base/'IENative.exe').read_bytes()==(release/'IENative.exe').read_bytes()
(release/'reports/ie7-vista-preservation.json').write_text(json.dumps(preserved,indent=2))
manifest=json.loads((base/'package-manifest.json').read_text());manifest['experiment']='IE7 Vista UI with Protected Mode off on Windows 10; normal r13 runtimes preserved'
manifest['files']=[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
archive=release.with_suffix('.zip')
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'preserved':preserved},indent=2))
