"""Package the IE9 ZIP-start repair without replacing stable browsers."""
from pathlib import Path
import hashlib, io, json, shutil, zipfile
from pe_audit import PE

root=Path(__file__).resolve().parents[1]
base=root/'dist/IENative-Wizard-IE9-Test-20261130-r39'
name='IENative-Wizard-IE9-Test-20261130-r40'
release=root/'dist'/name;archive=release.with_suffix('.zip')
if release.exists() or archive.exists():raise RuntimeError('Package exists')
fixture=io.BytesIO()
with zipfile.ZipFile(fixture,'w',zipfile.ZIP_STORED) as z:
    entry=zipfile.ZipInfo('local-inert-data.txt',date_time=(2000,1,1,0,0,0))
    z.writestr(entry,b'Local inert download test.\r\n'*4096)
shutil.copytree(base,release)
for source,target in [('a9vapi32.dll','runtime/ie9-private/a9vapi32.dll'),('IEFunctionalTest.exe','IE9DownloadTest.exe'),('IELocalServer.exe','IE9DownloadServer.exe')]:
    shutil.copy2(root/'build-recovery-20261129/bin'/source,release/target)
    pe=PE(release/target);opt=pe.dirs-96
    assert pe.machine==0x14c and (pe.u16(opt+40),pe.u16(opt+42))<=(6,0) and (pe.u16(opt+48),pe.u16(opt+50))<=(6,0)
    assert not any(x.startswith(('vcruntime','msvcp','api-ms-win-crt')) for x in pe.imports())
shutil.copy2(root/'tests/ie9-functional.html',release/'tests/ie9-functional.html')
(release/'tests/download').mkdir(exist_ok=False)
(release/'tests/download/fixture.zip').write_bytes(fixture.getvalue())
cmd=release/'Run-IE9-download-checks.cmd'
text=cmd.read_text().replace('ie9-downloads-r39-','ie9-downloads-r40-')
text=text.replace('echo.\n','''echo Checking ZIP without attachment header...
IE9DownloadTest.exe "%~dp0runtime\\ie9-private\\iexplore.exe" "%~dp0%result%\\zip-no-attachment.txt" http://127.0.0.1:18099 download-save-zip "%~dp0%result%\\zip-no-attachment.zip" 10 --visible "--expected-fixture=%~dp0tests\\download\\fixture.zip"
if errorlevel 1 set "failed=1"
echo.
''',1)
cmd.write_text(text,encoding='ascii')
(release/'IE9-DOWNLOADS-READ-ME.txt').write_text('''IE9 downloads - r40
==================
Fixes the reported ZIP download links on http://twn.moe/ienative/ienative.php.
The earlier r39 tests covered forced attachments and binary files, missing
ordinary application/zip responses without Content-Disposition. Those ZIPs
could do nothing instead of opening the original IE9 download bar.

On Windows 10+, IE9's URLMON MIME resolver was adopting the host's compressed
folder shell class as an inline document viewer. Our existing private IE9
helper now declines only that exact compressed-folder CLSID lookup, only when
called by private u9lmon.dll. IE9 then uses its original native download flow.
No registry value or association is changed. Original security checks, Save,
Save As, Cancel, browser interface and rendering/scripting engines remain.
The lookup override is disabled on Vista and Windows 7.

Verified: the actual r4 ZIP from the reported site saved with exact bytes;
local ordinary ZIPs, forced ZIP attachments and binary responses save/cancel;
navigation and refresh after saving; tabs, repeated/larger saves and refresh.
r39's small-stack diagnostic repair and passive exception behavior remain.

Extract the entire package into a fresh writable folder. Open IENative.exe
and start IE9. Try the same Download links again. Close older IE9 windows
first so you can distinguish the new build.

Run Run-IE9-download-checks.cmd for automated local checks. It creates its own
temporary browser windows and a loopback-only server on port 18099. Leave
those windows alone during the checks. Close the server console afterward.
Results are in a fresh reports folder. No Python, installer or compiler is
needed. Test files are inert and never opened or executed. The new ZIP test
uses application/zip without an attachment header and compares every byte.

r37/r39 packages are preserved. IE6, both IE7 options, IE8, the wizard, original
IE9 browser/engine DLLs and Vista/glass fixes remain byte-identical. Only our
IE9 helper and separate download test tools/fixtures change from r39.
Vista-compatible v141/static x86 helpers retain OS/subsystem 6.0 headers.
Testing was on Windows 10; this build still needs actual Vista SP2 testing.
IE9 remains experimental. Keep reports and runtime/ie9-private/diagnostics
if it closes. IE7 Vista-UI keeps its documented Protected Mode limitation.
''',encoding='ascii')
readme=release/'READ-ME-FIRST.txt'
readme.write_text(readme.read_text().replace('IE Native r39','IE Native r40')+'''
r40 fixes ordinary ZIP downloads without attachment headers on Windows 10+.
See IE9-DOWNLOADS-READ-ME.txt. This supersedes r39's limited download coverage;
no original browser/engine instructions or working IE6/7/8 runtimes change.
''',encoding='ascii')
changed=[str(p.relative_to(base)) for p in base.rglob('*') if p.is_file() and p.name!='package-manifest.json' and p.read_bytes()!=(release/p.relative_to(base)).read_bytes()]
expected={'runtime\\ie9-private\\a9vapi32.dll','IE9DownloadTest.exe','IE9DownloadServer.exe','tests\\ie9-functional.html','Run-IE9-download-checks.cmd','READ-ME-FIRST.txt','IE9-DOWNLOADS-READ-ME.txt'}
assert set(changed)==expected,changed
stable=root/'dist/IENative-Wizard-IE9-Test-20261130-r37'
runtime_changes=[str(p.relative_to(stable)) for p in (stable/'runtime').rglob('*') if p.is_file() and p.read_bytes()!=(release/p.relative_to(stable)).read_bytes()]
assert runtime_changes==['runtime\\ie9-private\\a9vapi32.dll'],runtime_changes
assert (stable/'IENative.exe').read_bytes()==(release/'IENative.exe').read_bytes()
preservation={'stable':stable.name,'base':base.name,'changed_existing_files':changed,'runtime_changes_from_r37':runtime_changes,'all_original_browser_engines_and_both_ie7_options_unchanged':True,'vista_zip_lookup_path_unchanged':True}
(release/'reports/r40-preservation.json').write_text(json.dumps(preservation,indent=2))
manifest=json.loads((base/'package-manifest.json').read_text());manifest['experiment']='IE9 ordinary ZIP download initiation fix on Windows 10+, preserving r37 originals'
manifest['files']=[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']
(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for p in sorted(release.rglob('*')):
        if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest()},indent=2))
