"""Assemble a clean Vista test release from the immutable, confirmed r40 ZIP."""
from pathlib import Path
import argparse, hashlib, json, shutil, zipfile
from pe_audit import PE

root=Path(__file__).resolve().parents[1]
name='IENative-Vista-Complete-20261130-r41'
release=root/'dist'/name;archive=release.with_suffix('.zip')
stable=root/'dist/IENative-Wizard-IE9-Test-20261130-r40.zip'
stable_hash='fe27d83bf68459e71634c2b276d9c185e695f72e0ac34cb761e863999d29e8aa'
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--finalize',action='store_true');args=parser.parse_args()
assert hashlib.sha256(stable.read_bytes()).hexdigest()==stable_hash
prefix=stable.stem+'/'

if not args.finalize:
    if release.exists() or archive.exists():raise RuntimeError('Release already exists')
    release.mkdir()
    with zipfile.ZipFile(stable) as z:
        for item in z.infolist():
            if item.is_dir():continue
            relative=item.filename.removeprefix(prefix)
            if relative.startswith(('runtime/','tests/')):
                target=release/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(z.read(item))
        mappings={'IENative.exe':'IENative.exe','IENormalTest.exe':'build/Release/IENormalTest.exe',
                  'IEProbe.exe':'build/Release/IEProbe.exe','IE7FunctionalTest.exe':'tools/IE7FunctionalTest.exe',
                  'IEFunctionalTest.exe':'tools/IEFunctionalTest.exe','IE9DownloadTest.exe':'tools/IE9DownloadTest.exe',
                  'IE9DownloadServer.exe':'tools/IELocalServer.exe'}
        for source,destination in mappings.items():
            target=release/destination;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(z.read(prefix+source))
    (release/'reports').mkdir()
    (release/'reports/KEEP-REPORTS.txt').write_text('Test runs create fresh subfolders here. Keep these and runtime/ie9-private/diagnostics if a browser fails.\n',encoding='ascii')
    (release/'Start-local-tests.cmd').write_text('''@echo off
setlocal
cd /d "%~dp0"
if "%IE_NATIVE_TEST_SERVERS_READY%"=="1" exit /b 0
echo Starting three local-only test servers. Keep their console windows open.
start "IE7 local tests" "%~dp0tools\\IELocalServer.exe" "%~dp0tests" 18187 7
start "IE6 and IE8 local tests" "%~dp0tools\\IELocalServer.exe" "%~dp0tests" 18188 8
start "IE9 local tests" "%~dp0tools\\IELocalServer.exe" "%~dp0tests" 18189 9
echo IE6: http://127.0.0.1:18188/native-page.html
echo IE7: http://127.0.0.1:18187/page-a.html
echo IE8: http://127.0.0.1:18188/page-a.html
echo IE9: http://127.0.0.1:18189/page-a.html
echo Manual guide: http://127.0.0.1:18188/vista-test.html
exit /b 0
''',encoding='ascii')
    commands=['''@echo off
setlocal
cd /d "%~dp0"
set "IE_NATIVE_FORCE_XP="
set "IE_NATIVE_IE7_VISTA="
set "IE_NATIVE_IE7_VISTA_UI_ONLY="
set "result=reports\\vista-check-%RANDOM%-%RANDOM%"
if exist "%result%" exit /b 2
mkdir "%result%"
if errorlevel 1 exit /b 2
ver > "%result%\\windows-version.txt"
set "failed=0"
call Start-local-tests.cmd
ping -n 3 127.0.0.1 >nul
echo Running bounded checks. Leave the temporary test windows alone.
echo IE6 refresh...
"%~dp0build\\Release\\IENormalTest.exe" "%~dp0runtime\\ie6-private\\iexplore.exe" "%~dp0%result%\\ie6-refresh.txt" --url=http://127.0.0.1:18188/refresh-recalc.html --refresh-count=30 --refresh-delay=100
set "code=%errorlevel%"
echo ie6-refresh exit=%code% >> "%result%\\summary.txt"
if not "%code%"=="0" set "failed=1"
''']
    for version,tool in [(7,'IE7FunctionalTest.exe'),(8,'IEFunctionalTest.exe'),(9,'IE9DownloadTest.exe')]:
        scenarios=['navigation','tabs','refresh','download-cancel']
        if version==9:scenarios+=['download-save','download-save-large','download-save-repeat','download-save-zip']
        for scenario in scenarios:commands.append(f'call :functional ie{version}-{scenario} ie{version}-private {tool} {scenario} 1818{version}\n')
    commands.append('''echo.
echo Results: %result%
if "%failed%"=="0" (echo All automated checks passed.) else (echo A check failed. Keep this reports folder.)
echo Also follow the manual glass, address bar and Save checks in READ-ME-FIRST.txt.
echo Close the three local server consoles when finished.
pause
exit /b %failed%

:functional
echo Checking %~1...
if "%~4"=="download-save-zip" goto zip
"%~dp0tools\\%~3" "%~dp0runtime\\%~2\\iexplore.exe" "%~dp0%result%\\%~1.txt" http://127.0.0.1:%~5 %~4 "%~dp0%result%\\%~1.bin" 30
goto recorded
:zip
"%~dp0tools\\%~3" "%~dp0runtime\\%~2\\iexplore.exe" "%~dp0%result%\\%~1.txt" http://127.0.0.1:%~5 %~4 "%~dp0%result%\\%~1.zip" 30 "--expected-fixture=%~dp0tests\\download\\fixture.zip"
:recorded
set "code=%errorlevel%"
echo %~1 exit=%code% >> "%result%\\summary.txt"
if not "%code%"=="0" set "failed=1"
exit /b 0
''')
    (release/'Run-Vista-checks.cmd').write_text(''.join(commands),encoding='ascii')
    for filename,variable in [('Start-XP-fallback.cmd','IE_NATIVE_FORCE_XP'),('Start-without-modern-glass.cmd','IE_NATIVE_DISABLE_MODERN_GLASS')]:
        (release/'tools'/filename).write_text('@echo off\nsetlocal\ncd /d "%~dp0.."\nset "'+variable+'=1"\nstart "" "%cd%\\IENative.exe"\n',encoding='ascii')
    (release/'READ-ME-FIRST.txt').write_text('''IE Native - complete Vista test build r41
========================================
Stable browser baseline: user-confirmed r40. This is a clean combined package,
not a new browser-engine revision. IE6, both IE7 options, IE8, IE9, the wizard,
all Vista/glass fixes and the working ZIP-download repair are unchanged.

START HERE
----------
1. Extract the ENTIRE ZIP to a fresh writable folder on Vista SP2, for example
   inside Documents. Keep all included folders together.
2. Close browsers from older test folders so the builds are easy to distinguish.
3. Run IENative.exe. Choose IE6, IE7, IE8 or experimental IE9, then Run.
No installer, administrator rights, Python, compiler or separate VC runtime
installation is needed for our static x86 helpers. Original IE9 still needs
its usual Vista prerequisites; actual Vista IE9 validation remains pending.
The original browser interface and Trident/script engines are preserved.

The IE7 wizard retains both choices. On real Vista, use the normal IE7 choice;
the extra Vista-interface option is for newer Windows hosts and stays disabled
on Vista. On Windows 10 it retains its documented Protected Mode-off limit.

LOCAL TESTS - NO INTERNET REQUIRED
---------------------------------
Double-click Start-local-tests.cmd and keep its three server consoles open.
Run each browser from IENative.exe and type the corresponding local address:
  IE6  http://127.0.0.1:18188/native-page.html
  IE7  http://127.0.0.1:18187/page-a.html
  IE8  http://127.0.0.1:18188/page-a.html
  IE9  http://127.0.0.1:18189/page-a.html
An overview is at http://127.0.0.1:18188/vista-test.html.

Check each version for startup, normal/maximized window layout, glass, Back
button and address/search fields. Type in the address bar, focus/unfocus it,
resize, switch tabs where supported, and watch for black/clipped controls.
Test navigation, Back/Forward, tabs and repeated refresh. In IE6 also try:
  http://127.0.0.1:18188/refresh-recalc.html
Test Save and Save As to a fresh folder, then Cancel a slow download, and
continue browsing afterward. IE9 also has a ZIP link without an attachment
header. The data fixtures are inert; choose Save rather than Open.
The binary fixture is 65,536 bytes; its SHA256 is:
  f8a38b49873588eea0fa55c178b2ad20a05eb7f3eccf55623323405fdec79fe9
Close the three server consoles after testing.

COMBINED AUTOMATED CHECK
------------------------
Run Run-Vista-checks.cmd. It starts those same local servers and runs 17
bounded cases: IE6 recalculation/refresh; IE7/8 navigation, tabs, refresh and
download cancellation; IE9 those cases plus Save As, a 4 MiB file, repeated
saves and an ordinary ZIP. It closes only its own temporary browser windows.
Leave those windows alone while it runs. Results go to a NEW reports subfolder
each time. summary.txt lists every exit code; zero means success.
If local servers are already running from this package, they can be reused;
new server consoles may report the port is busy and exit. Close all local test
servers before switching to another package. Manual appearance and IE6/7/8
Save checks are still needed even if automation passes.

IF SOMETHING FAILS
-----------------
Keep the entire new reports subfolder. If IE9 closes, also keep any files under
runtime\\ie9-private\\diagnostics. First-chance AV dumps may describe handled
faults and do not alone establish a crash. Record which browser, action and
local page failed, plus any dialog/error. The wizard's Debug options still
work; their supporting binaries are under build\\Release, so keep that folder.
Optional comparison launchers are under tools: Start-XP-fallback.cmd and
Start-without-modern-glass.cmd. They affect only their own launcher children.

STATUS
------
r40 remains the immutable stable checkpoint. All browser runtimes and the
launcher in this package are byte-identical to its archived files. Reports
start clean; old release history and experiments are not bundled.
Our helpers target Vista SP2 x86 using v141/static runtime and 6.0 headers.
Some original Microsoft IE9 binaries keep their vendor 6.1 header fields.
Windows 10 host checks do not replace testing on an actual Vista SP2 system.
IE9 remains experimental; IE10/11 are not included. No system DLL replacement,
global COM registration, file-association or glass-tool change is performed.
''',encoding='ascii')
    (release/'tests/vista-test.html').write_text('''<!doctype html><html><head><title>IE Native Vista tests</title>
<style>body{font:14px Tahoma;margin:30px;color:#18324b}h1{color:#00599e}li{margin:12px 0}</style></head>
<body><h1>IE Native - Vista test build r41</h1><p>Open each link in the matching browser from IENative.exe.</p><ul>
<li><a href="http://127.0.0.1:18188/native-page.html">IE6 rendering</a> and <a href="http://127.0.0.1:18188/refresh-recalc.html">refresh/recalculation</a></li>
<li><a href="http://127.0.0.1:18187/page-a.html">IE7 navigation, tabs and downloads</a></li>
<li><a href="http://127.0.0.1:18188/page-a.html">IE8 navigation, tabs and downloads</a></li>
<li><a href="http://127.0.0.1:18189/page-a.html">IE9 navigation, tabs, downloads and ZIP</a></li></ul>
<p>Check glass, address/search fields, Back/Forward, resizing, refreshing and Save/Cancel. Follow READ-ME-FIRST.txt.</p>
<p>Keep all three local server consoles open until finished. All pages are served locally.</p></body></html>''',encoding='ascii')

if not release.is_dir() or archive.exists():raise RuntimeError('Expected an unarchived staged release')
with zipfile.ZipFile(stable) as z:
    runtime_files=[item for item in z.infolist() if item.filename.startswith(prefix+'runtime/') and not item.is_dir()]
    assert all((release/item.filename.removeprefix(prefix)).read_bytes()==z.read(item) for item in runtime_files)
    assert (release/'IENative.exe').read_bytes()==z.read(prefix+'IENative.exe')
helper_paths=['build/Release/IENormalTest.exe','build/Release/IEProbe.exe','tools/IELocalServer.exe','tools/IE7FunctionalTest.exe','tools/IEFunctionalTest.exe','tools/IE9DownloadTest.exe']
for relative in helper_paths:
    pe=PE(release/relative);opt=pe.dirs-96
    assert pe.machine==0x14c and (pe.u16(opt+40),pe.u16(opt+42))<=(6,0) and (pe.u16(opt+48),pe.u16(opt+50))<=(6,0)
    assert not any(x.startswith(('vcruntime','msvcp','api-ms-win-crt')) for x in pe.imports())
preservation={'stable_r40_sha256':stable_hash,'runtime_files_verified':len(runtime_files),'all_runtime_bytes_unchanged':True,'launcher_bytes_unchanged':True,'vista_execution_verified':False}
(release/'reports/BUILD-CHECKPOINT.json').write_text(json.dumps(preservation,indent=2))
manifest={'target':'Windows Vista SP2 x86','baseline':'stable r40','release':name,'vista_runtime_verified':False,'files':[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']}
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
if args.finalize:
    with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(release.rglob('*')):
            if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
    with zipfile.ZipFile(archive) as z:assert z.testzip() is None
    print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest()},indent=2))
else:print(json.dumps({'staged':str(release),**preservation},indent=2))
