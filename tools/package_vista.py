"""Build a portable ZIP from the preserved private runtimes and v141 outputs.

Run after a successful build. Never replace an existing release directory.
"""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import zipfile
import os
import subprocess
import xml.etree.ElementTree as ET
from modern_manifest import add_awareness,add_native_controls

from pe_audit import PE

root = Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--name',default='IENative-Vista-Test-20261129')
parser.add_argument('--ie9-runtime',type=Path,help='Include a separately staged experimental IE9 runtime')
parser.add_argument('--modern-child-surfaces',action='store_true',help='Add awareness entries required for opaque Windows 8+ native child surfaces')
args=parser.parse_args()
name=args.name
if Path(name).name!=name or name in ('.','..'):
    parser.error('name must be a directory name')
release = root / 'dist' / name
release.mkdir(parents=True, exist_ok=False)
binary = root / 'build-recovery-20261129/bin'
for filename in ['IENative.exe', 'IENormalTest.exe', 'IEFunctionalTest.exe', 'IEProbe.exe', 'IELocalServer.exe']:
    shutil.copy2(binary / filename, release / filename)
for version in (6, 7, 8):
    source = root / f'runtime/ie{version}-private'
    for path in source.rglob('*'):
        if not path.is_file():
            continue
        relative = path.relative_to(source)
        if 'diagnostics' in relative.parts or any(x in path.name.lower() for x in ('.before-', '.previous', '.unused', '.disabled')):
            continue
        if path.suffix.lower() in ('.log', '.dmp', '.json', '.txt', '.pdb'):
            continue
        target = release / f'runtime/ie{version}-private' / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, target)
for version in (7,8):
    for shim in (f'k{version}rnel32.dll',f'u{version}theme.dll'):
        shutil.copy2(binary/shim,release/f'runtime/ie{version}-private'/shim)
if args.ie9_runtime:
    ie9_source=(root/args.ie9_runtime).resolve()
    if ie9_source.parent!=(root/'runtime').resolve() or not ie9_source.name.startswith('ie9-private-'):
        raise RuntimeError('IE9 source must be an isolated ie9-private-* runtime')
    shutil.copytree(ie9_source,release/'runtime/ie9-private',ignore=shutil.ignore_patterns('*.log','*.dmp','diagnostics'))
shutil.copytree(root / 'tests', release / 'tests')
(release / 'reports').mkdir()
if args.modern_child_surfaces:
    sdk=Path(os.environ['ProgramFiles(x86)'])/'Windows Kits/10/bin'
    mt=sorted(sdk.glob('*/x86/mt.exe'),reverse=True)[0]
    records=[]
    for version in (7,8):
        exe=release/f'runtime/ie{version}-private/iexplore.exe'
        before=hashlib.sha256(exe.read_bytes()).hexdigest()
        manifest=release/f'reports/ie{version}-awareness.manifest'
        subprocess.run([str(mt),'-nologo','-inputresource:'+str(exe)+';#1','-out:'+str(manifest)],check=True)
        document=ET.parse(manifest);assembly=document.getroot()
        previous_com=[ET.tostring(e) for e in assembly if e.tag.endswith(('file','comInterfaceExternalProxyStub'))]
        add_awareness(assembly)
        if version==7:add_native_controls(assembly)
        assert previous_com==[ET.tostring(e) for e in assembly if e.tag.endswith(('file','comInterfaceExternalProxyStub'))]
        ET.indent(assembly)
        document.write(manifest,encoding='utf-8',xml_declaration=True)
        subprocess.run([str(mt),'-nologo','-manifest',str(manifest),'-outputresource:'+str(exe)+';#1'],check=True)
        records.append({'version':version,'before_sha256':before,'after_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),'change':'Supported-OS awareness; IE7 original common-controls v6 dependency restored. Private COM records preserved.'})
    (release/'reports/modern-awareness.json').write_text(json.dumps(records,indent=2))
(release / 'reports/READ-ME.txt').write_text('Diagnostic results are written here. Keep this folder when returning Vista test results.\n', encoding='ascii')
readme = '''IE Native - portable Vista SP2 x86 test build
================================================

Extract the ENTIRE ZIP into a writable folder such as Documents. Run
IENative.exe from the extracted folder. Keep runtime/ beside it.
No installation, administrator rights, Visual Studio or Python is required.
The original IE6, IE7 and experimental IE8 interfaces/engines are included.
The user confirmed IE7/8 glass and Back/address layout on Vista in r4.
Comprehensive Vista functional testing is still required.

LOCAL PAGES (no Internet connection needed)
1. Double-click Start-local-pages.cmd. Keep the local server window open.
2. Use the launcher to open a browser and type one of these addresses:
   http://127.0.0.1:18088/native-page.html       (IE6 markers)
   http://127.0.0.1:18088/native-page-ie7.html   (IE7 markers)
   http://127.0.0.1:18088/page-a.html           (IE8 navigation/downloads)
3. In IE8, use Navigate to B, Back/Forward, the form, and new tabs. Refresh.
4. Click Download local inert data and choose Save. Save the file in this
   folder as vista-download.bin. Do not choose Open. The expected file size
   is 65,536 bytes. A SHA-256 is listed in package-manifest.json.
5. Click Download slowly and cancel it, then continue navigating.
6. Close browsers and the local server window when finished.

AUTOMATED CHECKS
After starting the local server, double-click Run-IE8-checks.cmd. It writes
reports/ on an inactive private desktop and does not use a debugger.
Navigation, tabs, refresh and download cancellation passed on Windows 10
19044. A real foreground Save was also verified byte-for-byte with user
assistance. The inactive-desktop automation cannot satisfy the original
download activation guard, so background Save is not counted as a browser
failure or as a passing test. Test Save manually on Vista as described above.

RETURNING DIAGNOSTICS
Keep any Windows error text/code and the reports/ folder. If a browser
fails to start, record which version and whether the launcher itself opens.
For an IE8 startup trace, run:
  IEProbe.exe runtime\\ie8-private\\iexplore.exe reports\\vista-ie8-trace.txt --url=http://127.0.0.1:18088/page-a.html
That trace is diagnostic and intentionally bounds the browser lifetime.
Normal launches from IENative.exe remain open until you close them.

Stock Vista testing is still needed. Modern TLS/websites and general-purpose
browsing are outside the verified local tests. The Microsoft browser files
are privately staged; no system DLL replacement or global COM registration
is required. The IE6 recalculation fix is included.
'''
(release / 'READ-ME-FIRST.txt').write_text(readme, encoding='ascii')
(release / 'Start-local-pages.cmd').write_text('@echo off\ncd /d "%~dp0"\nstart "IE Native local pages" "%~dp0IELocalServer.exe" "%~dp0tests" 18088\nstart "" "%~dp0IENative.exe"\n', encoding='ascii')
if args.ie9_runtime:
    (release/'Start-IE9-local-pages.cmd').write_text('@echo off\ncd /d "%~dp0"\nstart "IE9 local pages" "%~dp0IELocalServer.exe" "%~dp0tests" 18089 9\nstart "" "%~dp0IENative.exe"\n',encoding='ascii')
    ie9_readme='''\nEXPERIMENTAL IE9\nIE9 uses its original Vista x86 IEFRAME, MSHTML and Chakra engine. It passed\nlocal document-mode-9 Canvas/SVG/JSON/ES5, navigation, tabs and bounded refresh\ntests on the development host. Actual Vista IE9 behavior and downloads need\nvalidation. Start-IE9-local-pages.cmd starts a separate loopback server.\nChoose Internet Explorer 9 in the launcher and test these local addresses:\n  http://127.0.0.1:18089/native-page-ie9.html\n  http://127.0.0.1:18089/page-a.html\nRecord any startup error and whether the feature page reports all checks.\nIE9 may require Vista's original Platform Update components; no prerequisite\ninstaller or browser installer is executed by this package. The IE9 engine\nDLLs retain Microsoft's original Vista-distribution PE version fields, some\nof which are 6.1; our own helpers retain the 6.0 target. No header lowering\nis used.\nAn intermittent IE9 MSHTML close was reported on Windows 10. The exact cause\nis still under investigation. This build records the first engine/frame\naccess violation in runtime\\ie9-private\\diagnostics without suppressing it.\nKeep that folder if IE9 closes. It is local diagnostic evidence; nothing is\nautomatically uploaded. The verified Vista IE7/8 sizing path is preserved.\n'''
    with (release/'READ-ME-FIRST.txt').open('a',encoding='ascii') as stream:stream.write(ie9_readme)
    with (release/'READ-ME-FIRST.txt').open('a',encoding='ascii') as stream:
        stream.write('''\nIE9 FOLLOW-UP\nThe private COM manifest now includes all 248 native IEProxy interfaces,\nincluding 46 omitted from the first build. Windows activation-section checks\nverify those mappings. No system registrations or settings are changed.\nThe reported intermittent close is not yet confirmed resolved on the original\nlive sequence. A broader OLE/add-on-isolation experiment caused HTTP binding\nfailures in an extra test and is not included in this release. Keep any IE9\ndiagnostics if a close recurs.\n''')
    commands9=['@echo off','cd /d "%~dp0"','echo Start-IE9-local-pages.cmd must already be running.','set "testsFailed=0"']
    for scenario in ('navigation','tabs','refresh'):
        commands9 += [f'IEFunctionalTest.exe "%~dp0runtime\\ie9-private\\iexplore.exe" "%~dp0reports\\vista-ie9-{scenario}.txt" http://127.0.0.1:18089 {scenario} "%~dp0reports\\ie9-unused.bin" 100','if errorlevel 1 set "testsFailed=1"']
    commands9 += ['echo Completed. Failure flag: %testsFailed%','pause','exit /b %testsFailed%']
    (release/'Run-IE9-checks.cmd').write_text('\n'.join(commands9)+'\n',encoding='ascii')
(release / 'Start-XP-fallback.cmd').write_text('@echo off\nsetlocal\ncd /d "%~dp0"\nset "IE_NATIVE_FORCE_XP=1"\nstart "" "%~dp0IENative.exe"\n',encoding='ascii')
readme_update='''\nVISTA UI UPDATE\nThe launcher preserves alpha in the extended glass header and back button.\nNavigation-band sizing is applied on Vista as well as modern hosts. IE7/IE8\nuse their native Vista version path on real Vista, allowing their original\nVista broker/glass integration. Later hosts keep the working XP code path.\nThe r2 glass changes were confirmed working by the user on Vista. The latest\nupdate also prevents a negative leading inset from clipping the Back button\nand removes a negative native toolbar indent only when one is present.\nStart-XP-fallback.cmd retains the previous XP path for comparison; close the\nbrowser being compared before launching the alternate path. No system settings\nare changed by the fallback. Check-Vista-UI.cmd records the native band bounds,\naddress paint, search and original icon checks in reports/.\n'''
with (release/'READ-ME-FIRST.txt').open('a',encoding='ascii') as stream:
    stream.write(readme_update)
with (release/'READ-ME-FIRST.txt').open('a',encoding='ascii') as stream:
    stream.write('''\nWINDOWS 10 GLASS AND COMPACT LAUNCHER\nIE7/8 request DWM glass for their original navigation row on Windows 8+ and\nretain opaque address/search controls. OpenGlass or DWMBlurGlass supplies the\nAero effect; this package does not install or reconfigure either utility.\nVista keeps the original browser glass path and confirmed Back/address fixes.\nFor comparison, Start-without-modern-glass.cmd disables only this new path\nfor browsers launched from that launcher. The launcher uses a shorter header,\ntighter margins and a compact footer, following the Windows 7 wizard layout.\n''')
(release/'Start-without-modern-glass.cmd').write_text('@echo off\nsetlocal\ncd /d "%~dp0"\nset "IE_NATIVE_DISABLE_MODERN_GLASS=1"\nstart "" "%~dp0IENative.exe"\n',encoding='ascii')
(release/'Check-Vista-UI.cmd').write_text('@echo off\ncd /d "%~dp0"\nIENormalTest.exe "%~dp0runtime\\ie7-private\\iexplore.exe" "%~dp0reports\\vista-ie7-ui.txt" --ui-checks\nIENormalTest.exe "%~dp0runtime\\ie8-private\\iexplore.exe" "%~dp0reports\\vista-ie8-ui.txt" --ui-checks\necho Results are in reports.\npause\n',encoding='ascii')
commands = ['@echo off', 'cd /d "%~dp0"', 'echo Start-local-pages.cmd must already be running.', 'echo Results will be written to reports.', 'if not exist reports mkdir reports', 'set "testsFailed=0"']
for scenario in ('navigation', 'tabs', 'refresh', 'download-cancel'):
    commands += [f'IEFunctionalTest.exe "%~dp0runtime\\ie8-private\\iexplore.exe" "%~dp0reports\\vista-ie8-{scenario}.txt" http://127.0.0.1:18088 {scenario} "%~dp0reports\\cancelled.bin" 100',
                 'if errorlevel 1 set "testsFailed=1"']
commands += ['echo Completed. Failure flag: %testsFailed%', 'echo Saved downloads require the manual test in READ-ME-FIRST.txt.', 'pause', 'exit /b %testsFailed%']
(release / 'Run-IE8-checks.cmd').write_text('\n'.join(commands)+'\n', encoding='ascii')
entries = []
for path in sorted(release.rglob('*')):
    if not path.is_file():
        continue
    row = {'file': str(path.relative_to(release)), 'size': path.stat().st_size,
           'sha256': hashlib.sha256(path.read_bytes()).hexdigest()}
    if path.suffix.lower() in ('.dll', '.exe'):
        pe = PE(path)
        optional = pe.dirs - 96
        os_version = [pe.u16(optional+40), pe.u16(optional+42)]
        subsystem = [pe.u16(optional+48), pe.u16(optional+50)]
        vendor_vista_header=False
        relative=path.relative_to(release)
        if args.ie9_runtime and relative.parts[:2]==('runtime','ie9-private'):
            original=ie9_source/Path(*relative.parts[2:])
            if original.exists() and path.name.lower() not in ('a9vapi32.dll','i9view.dll'):
                vendor=PE(original);vendor_optional=vendor.dirs-96
                vendor_vista_header=(os_version==[vendor.u16(vendor_optional+40),vendor.u16(vendor_optional+42)] and subsystem==[vendor.u16(vendor_optional+48),vendor.u16(vendor_optional+50)] and os_version<=[6,1] and subsystem<=[6,1])
        if pe.machine != 0x14c or ((os_version > [6, 0] or subsystem > [6, 0]) and not vendor_vista_header):
            raise RuntimeError(f'Binary exceeds Vista x86 header target: {path}')
        row.update(machine=hex(pe.machine), os_version=os_version, subsystem=subsystem)
        if vendor_vista_header and (os_version>[6,0] or subsystem>[6,0]):
            row['vendor_vista_distribution_header_preserved']=True
    entries.append(row)
payload = bytes((i*31+17) % 256 for i in range(65536))
(release / 'package-manifest.json').write_text(json.dumps({
    'target': 'Windows Vista SP2 x86', 'vista_runtime_verified': False,
    'expected_download_sha256': hashlib.sha256(payload).hexdigest(),
    'files': entries}, indent=2))
archive = root / 'dist' / (name + '.zip')
with zipfile.ZipFile(archive, 'x', zipfile.ZIP_DEFLATED, allowZip64=False, compresslevel=6) as z:
    for path in sorted(release.rglob('*')):
        if path.is_file():
            z.write(path, str(Path(name) / path.relative_to(release)))
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
print('Portable folder:', release)
print('ZIP:', archive)
print('ZIP bytes:', archive.stat().st_size)
print('ZIP SHA256:', hashlib.sha256(archive.read_bytes()).hexdigest())
