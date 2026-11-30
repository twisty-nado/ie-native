"""Launcher-only glass focus repair plus read-only Vista IE9 diagnostics."""
from pathlib import Path
import hashlib,json,zipfile
from pe_audit import PE

root=Path(__file__).resolve().parents[1]
base=root/'dist/IENative-Vista-Complete-20261130-r41.zip'
assert hashlib.sha256(base.read_bytes()).hexdigest()=='9fa2329776e1161a63ff5add8086ffb46e0b7392e2d5e88fdfabc46a2a2ff385'
name='IENative-Vista-Complete-20261130-r42';release=root/'dist'/name;archive=release.with_suffix('.zip')
if release.exists() or archive.exists():raise RuntimeError('Release exists')
release.mkdir();prefix=base.stem+'/'
with zipfile.ZipFile(base) as z:
 for item in z.infolist():
  if not item.is_dir():
   path=release/item.filename.removeprefix(prefix);path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(z.read(item))
for source,target in [('IENative.exe','IENative.exe'),('IEVistaGraphics.exe','tools/IEVistaGraphics.exe')]:
 path=release/target;path.write_bytes((root/'build-recovery-20261129/bin'/source).read_bytes())
 pe=PE(path);opt=pe.dirs-96
 assert pe.machine==0x14c and (pe.u16(opt+40),pe.u16(opt+42))<=(6,0) and (pe.u16(opt+48),pe.u16(opt+50))<=(6,0)
 assert not any(x.startswith(('vcruntime','msvcp','api-ms-win-crt')) for x in pe.imports())
for mode in (9,7):
 (release/f'tests/ie9-vista-basic-{mode}.html').write_text('''<!doctype html><html><head><meta http-equiv="X-UA-Compatible" content="IE='''+str(mode)+'''"><title>Vista IE9 basic mode '''+str(mode)+'''</title></head>
<body bgcolor="#fff2bf" text="#000000"><h1>Plain local HTML is visible</h1>
<p>LOCAL_PAGE_MARKER_9_8112</p><p>This page uses text and a body colour, without canvas, SVG or advanced CSS.</p>
<p id="script">SCRIPT_PENDING</p><script>document.getElementById('script').innerHTML='SCRIPT_MARKER_'+'PASSED: '+(6*7)+' DOCUMENT_MODE='+document.documentMode;</script>
</body></html>''',encoding='ascii')
(release/'Collect-IE9-Vista.cmd').write_text('''@echo off
setlocal
cd /d "%~dp0"
set "result=reports\\ie9-vista-%RANDOM%-%RANDOM%"
if exist "%result%" exit /b 2
mkdir "%result%"
if errorlevel 1 exit /b 2
ver > "%result%\\windows-version.txt"
echo Checking system graphics libraries without changing settings...
"%~dp0tools\\IEVistaGraphics.exe" "%~dp0%result%\\graphics.txt"
call Start-local-tests.cmd
ping -n 3 127.0.0.1 >nul
echo Opening three temporary IE9 test windows, one at a time.
echo Leave them alone; each closes automatically after its snapshot.
"%~dp0build\\Release\\IENormalTest.exe" "%~dp0runtime\\ie9-private\\iexplore.exe" "%~dp0%result%\\basic-9.txt" --url=http://127.0.0.1:18189/ie9-vista-basic-9.html --wait-ms=8000 --visible
"%~dp0build\\Release\\IENormalTest.exe" "%~dp0runtime\\ie9-private\\iexplore.exe" "%~dp0%result%\\basic-7.txt" --url=http://127.0.0.1:18189/ie9-vista-basic-7.html --wait-ms=8000 --visible
"%~dp0build\\Release\\IENormalTest.exe" "%~dp0runtime\\ie9-private\\iexplore.exe" "%~dp0%result%\\advanced-9.txt" --url=http://127.0.0.1:18189/native-page-ie9.html --wait-ms=8000 --visible --assert-local-page
echo IE9 Vista diagnostic collection > "%result%\\IE9-Vista-Diagnostics.txt"
for %%F in (windows-version.txt graphics.txt basic-9.txt basic-9.txt.windows.txt basic-7.txt basic-7.txt.windows.txt advanced-9.txt advanced-9.txt.windows.txt) do (
 echo. >> "%result%\\IE9-Vista-Diagnostics.txt"
 echo ===== %%F ===== >> "%result%\\IE9-Vista-Diagnostics.txt"
 if exist "%result%\\%%F" type "%result%\\%%F" >> "%result%\\IE9-Vista-Diagnostics.txt"
)
echo.
echo Collected: %result%\\IE9-Vista-Diagnostics.txt
echo Keep the screenshots in that same folder too.
echo No browser, graphics, security or system setting was changed.
echo Close the three local server consoles when finished.
pause
exit /b 0
''',encoding='ascii')
readme=release/'READ-ME-FIRST.txt';text=readme.read_text().replace('test build r41','test build r42')
text=text.replace('not a new browser-engine revision. IE6, both IE7 options, IE8, IE9, the wizard,\nall Vista/glass fixes and the working ZIP-download repair are unchanged.', 'not a new browser-engine revision. All browser runtimes are unchanged. The\nlauncher Back button now uses a native theme highlight for keyboard focus on\nglass, avoiding an XOR focus rectangle with invalid alpha pixels.')
text=text.replace('All browser runtimes and the\nlauncher in this package are byte-identical to its archived files.', 'All browser runtimes are byte-identical to its archived files; the launcher\nhas only the Back-button paint repair.')
text+='''
r42 VISTA FOLLOW-UP
------------------
IE6/7/8 were reported working on Vista. IE9 receives local HTML and its title
but can display a blank document. Having IE7 installed alone does not establish
the cause. IE9's runtime is preserved while collecting evidence.
Run Collect-IE9-Vista.cmd on Vista. It checks system graphics DLL availability
and Direct2D/DirectWrite factory creation, then captures plain IE9-mode HTML,
IE7 compatibility-mode HTML and the advanced IE9 fixture. It records document
ready state/body/script markers and loaded module paths, plus screenshots.
Send back the generated IE9-Vista-Diagnostics.txt from its fresh reports folder.
This is read-only diagnosis; it installs nothing and changes no preferences.
Also check whether the launcher Back button now looks clean on Vista.
'''
readme.write_text(text,encoding='ascii')
with zipfile.ZipFile(base) as z:
 runtime=[item for item in z.infolist() if item.filename.startswith(prefix+'runtime/') and not item.is_dir()]
 assert all((release/item.filename.removeprefix(prefix)).read_bytes()==z.read(item) for item in runtime)
(release/'reports/r42-preservation.json').write_text(json.dumps({'runtime_files_verified':len(runtime),'all_browser_runtime_bytes_unchanged_from_r41_and_r40':True,'launcher_change':'Glass Back keyboard-focus painting','ie9_vista_blank_page_cause':'unconfirmed; targeted read-only diagnostic added'},indent=2))
(release/'reports/BUILD-CHECKPOINT.json').write_text(json.dumps({'stable_r40_sha256':'fe27d83bf68459e71634c2b276d9c185e695f72e0ac34cb761e863999d29e8aa','runtime_files_verified':len(runtime),'all_runtime_bytes_unchanged':True,'launcher_bytes_unchanged':False,'launcher_change':'Glass Back keyboard-focus painting','vista_execution_verified':False},indent=2))
overview=release/'tests/vista-test.html';overview.write_text(overview.read_text().replace('build r41','build r42'),encoding='ascii')
manifest={'release':name,'target':'Windows Vista SP2 x86','baseline':'stable r40 runtimes','vista_back_visual_confirmation_pending':True,'files':[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']}
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for p in sorted(release.rglob('*')):
  if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest()},indent=2))
