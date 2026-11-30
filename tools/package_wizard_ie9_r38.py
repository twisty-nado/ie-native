"""Add native IE9 download checks to an unchanged r37 browser checkpoint."""
from pathlib import Path
import hashlib, json, shutil, zipfile
from pe_audit import PE

root = Path(__file__).resolve().parents[1]
base = root / 'dist/IENative-Wizard-IE9-Test-20261130-r37'
name = 'IENative-Wizard-IE9-Test-20261130-r38'
release = root / 'dist' / name
archive = release.with_suffix('.zip')
if release.exists() or archive.exists():
    raise RuntimeError('Package already exists')
assert hashlib.sha256(base.with_suffix('.zip').read_bytes()).hexdigest() == 'b592ddf5586a74c55cf49369a4177f32ba6b9a1c24ef4c9798eb67f29ab1f3e2'
shutil.copytree(base, release)
for source, target in [('IEFunctionalTest.exe', 'IE9DownloadTest.exe'), ('IELocalServer.exe', 'IE9DownloadServer.exe')]:
    shutil.copy2(root / 'build-recovery-20261129/bin' / source, release / target)
    pe = PE(release / target)
    opt = pe.dirs - 96
    assert pe.machine == 0x14c
    assert (pe.u16(opt+40), pe.u16(opt+42)) <= (6, 0)
    assert (pe.u16(opt+48), pe.u16(opt+50)) <= (6, 0)
    assert not any(x.startswith(('vcruntime', 'msvcp', 'api-ms-win-crt')) for x in pe.imports())
shutil.copy2(root / 'tests/ie9-functional.html', release / 'tests/ie9-functional.html')
(release / 'Run-IE9-download-checks.cmd').write_text('''@echo off
setlocal
cd /d "%~dp0"
set "result=reports\\ie9-downloads-r38-%RANDOM%-%RANDOM%"
if exist "%result%" exit /b 2
mkdir "%result%"
if errorlevel 1 exit /b 2
echo Starting a loopback-only fixture server on port 18099.
echo Close its console window after the checks finish.
start "IE9 download fixture server" "%~dp0IE9DownloadServer.exe" "%~dp0tests" 18099 9
ping -n 2 127.0.0.1 >nul
set "failed=0"
for %%S in (download-save download-save-large download-save-repeat download-cancel navigation tabs refresh) do (
  echo Checking %%S...
  IE9DownloadTest.exe "%~dp0runtime\\ie9-private\\iexplore.exe" "%~dp0%result%\\%%S.txt" http://127.0.0.1:18099 %%S "%~dp0%result%\\%%S.bin" 30 --visible
  if errorlevel 1 set "failed=1"
)
echo.
echo Results: %result%
if "%failed%"=="0" (echo All native checks passed.) else (echo A check failed. Keep the reports and diagnostics.)
echo Close the IE9 download fixture server console when finished.
pause
exit /b %failed%
''', encoding='ascii')
(release / 'IE9-DOWNLOADS-READ-ME.txt').write_text('''IE9 downloads - r38
==================
Run IENative.exe normally. The original IE9 notification bar provides Save,
Save as and Cancel. No browser/engine or launcher changes from r37.

Run Run-IE9-download-checks.cmd for bounded native local checks. It opens its
own temporary IE9 windows and a loopback-only server on port 18099. Do not
interact with those windows while the checks run. Close the server console
afterward. Results and inert downloaded files are in a fresh reports folder.
No Python, compiler, installation or replacement download interface is needed.
The files are test data; they are never opened or executed. Save As tests
use only the new report folder, verify every byte, then navigate and refresh.

Checks: 64 KiB Save As, 4 MiB Save As, two successive saves across navigation,
cancel a slow response, navigation/history, independent tabs, 30 refreshes.
The developer runner also verified the main Save button against a unique file
in the existing configured Downloads folder, including exact saved bytes.
No download preference or system COM/glass settings were changed.

Finding: the earlier harness looked only for dialog windows. IE9 uses its
original notification bar, a Save split button and an activation delay. The
test tools now use those native controls and honor the delay. No runtime
download defect was reproduced, and no engine patch was necessary.

r37 remains the stable browser checkpoint. IE6, both IE7 options, IE8, IE9,
the wizard, and Vista fixes are byte-identical. New native test tools are x86,
statically linked, with Windows 6.0 OS/subsystem headers and Vista-era APIs.
Functional testing here was on Windows 10; Vista SP2 testing is still needed
with IE9 prerequisites. IE9 remains experimental and prior crash diagnostics
are retained. The second IE7 option keeps its documented Protected Mode limit.
''', encoding='ascii')
readme = release / 'READ-ME-FIRST.txt'
readme.write_text(readme.read_text().replace('IE Native r37', 'IE Native r38') + '\nSee IE9-DOWNLOADS-READ-ME.txt for the new native local download checks.\n', encoding='ascii')
changed = [str(p.relative_to(base)) for p in base.rglob('*') if p.is_file() and p.name != 'package-manifest.json' and p.read_bytes() != (release / p.relative_to(base)).read_bytes()]
assert set(changed) == {'READ-ME-FIRST.txt', 'tests\\ie9-functional.html'}, changed
(release / 'reports/r38-preservation.json').write_text(json.dumps({'base': base.name, 'changed_existing_files': changed, 'all_browser_runtimes_and_launcher_byte_identical': True, 'r37_zip_sha256': hashlib.sha256(base.with_suffix('.zip').read_bytes()).hexdigest()}, indent=2))
manifest = json.loads((base / 'package-manifest.json').read_text())
manifest['experiment'] = 'Unchanged r37 browsers with native IE9 download validation tools'
manifest['files'] = [{'file': str(p.relative_to(release)), 'size': p.stat().st_size, 'sha256': hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name != 'package-manifest.json']
(release / 'package-manifest.json').write_text(json.dumps(manifest, indent=2))
with zipfile.ZipFile(archive, 'x', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file(): z.write(p, str(Path(name) / p.relative_to(release)))
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
print(json.dumps({'zip': str(archive), 'bytes': archive.stat().st_size, 'sha256': hashlib.sha256(archive.read_bytes()).hexdigest()}, indent=2))
