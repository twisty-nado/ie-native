"""Stage the r43 updater build using unchanged r40/r42 browser runtimes."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess,urllib.request,zipfile
from pe_audit import PE
root=Path(__file__).resolve().parents[1];name='IENative-Vista-Complete-20261130-r43';release=root/'dist'/name
parser=argparse.ArgumentParser();parser.add_argument('--finalize',action='store_true');parser.add_argument('--rebuild-unpublished',action='store_true');parser.add_argument('--bin-dir',type=Path,default=Path('build/Release'));args=parser.parse_args();binary_dir=root/args.bin_dir
baseline=root/'dist/IENative-Vista-Complete-20261130-r42.zip';expected='d20bf353cae433c611fec3cff50fc0414b78c18bdfa840aaa9a33f148e4080df'
if not baseline.exists():
    baseline.parent.mkdir(exist_ok=True)
    with urllib.request.urlopen('https://github.com/twisty-nado/ie-native/releases/download/r42/'+baseline.name,timeout=120) as response:data=response.read()
    assert hashlib.sha256(data).hexdigest()==expected
    with baseline.open('xb') as output:output.write(data)
assert hashlib.sha256(baseline.read_bytes()).hexdigest()==expected
if not args.finalize:
    if release.exists():raise RuntimeError('Stage exists')
    release.mkdir();prefix=baseline.stem+'/'
    with zipfile.ZipFile(baseline) as archive:
        for item in archive.infolist():
            if not item.is_dir():
                target=release/item.filename.removeprefix(prefix);target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(archive.read(item))
    for source,target in [('IENative.exe','IENative.exe'),('IEUpdater.exe','tools/IEUpdater.exe')]:shutil.copy2(binary_dir/source,release/target)
    transport=release/'tools/update-transport';transport.mkdir();shutil.copy2(root/'build-update-curl/src/Release/curl.exe',transport/'curl.exe');shutil.copy2(root/'downloads/updater-toolchain/cacert.pem',transport/'cacert.pem')
    licenses=transport/'licenses';licenses.mkdir()
    for source,target in [('curl-8.23.0/COPYING','curl.txt'),('mbedtls-3.6.8/LICENSE','mbedTLS.txt')]:shutil.copy2(root/'downloads/updater-toolchain'/source,licenses/target)
    with urllib.request.urlopen('https://raw.githubusercontent.com/nlohmann/json/v3.12.0/LICENSE.MIT',timeout=30) as response:(licenses/'nlohmann-json.txt').write_bytes(response.read())
    (licenses/'CA-bundle.txt').write_text('Mozilla CA bundle downloaded from https://curl.se/ca/cacert.pem; Mozilla certificate data is supplied under MPL 2.0. See https://curl.se/docs/caextract.html and https://www.mozilla.org/MPL/2.0/.\n',encoding='ascii')
    (release/'assets').mkdir();shutil.copy2(root/'assets/ie.ico',release/'assets/ie.ico')
    (release/'version.ini').write_text('[Build]\nRevision=43\nTag=r43\n',encoding='ascii')
    (release/'READ-ME-FIRST.txt').write_text('''IE Native r43 - installer and automatic update test build
=======================================================
All IE6/7/8/9 runtime files remain unchanged from the preserved r40/r42
baseline. Both IE7 choices, Vista fixes and r42's launcher Back paint repair
are retained. IE9's Vista blank-document issue is still under investigation.

INSTALLER
Download IENative-Setup-r43.exe and run it on Vista SP2 or later. It installs
for your Windows account, without administrator rights, into LocalAppData
under Programs\\IENative. Each release has a separate versions\\rNN folder.
The Start menu shortcut points to the new version. The previous version is
retained, with a previous-version shortcut when one exists. Do not remove the
older version folders if you want rollback. Existing portable folders and
open browser processes are not overwritten or terminated.

PORTABLE
Extract the whole ZIP to a fresh writable folder and run IENative.exe. All
supporting folders must stay together. Update installation uses the normal
per-user installer location; it leaves the portable folder untouched.

UPDATES
The launcher checks automatically at most once a day. Click Check for updates
to check immediately or turn automatic checks off. Stable releases are the
default; Include test prereleases is opt-in. Older releases are never selected
as upgrades. r40 remains stable and r42 remains a prerelease; this r43 test
build does not downgrade itself to r40.
Downloads use a bundled static x86 curl/mbedTLS client and CA bundle, rather
than relying on Vista's older browser TLS. HTTPS/certificate checks remain on.
The installer must match its SHA-256 file and GitHub digest when supplied.
You are asked before download and before installation. Installation closes
only its own launcher and leaves open browser windows alone. No browser engine,
global file association, system DLL or security setting is replaced.
Update preferences/logs are under LocalAppData\\IENative\\Updates.

VISTA TESTS
Start-local-tests.cmd opens the local servers. Run-Vista-checks.cmd performs
the combined local checks; keep its new reports folder on failure. For IE9's
blank page, run Collect-IE9-Vista.cmd and keep IE9-Vista-Diagnostics.txt and
the screenshots. Close the server consoles after testing. The installer and
new updater still need actual Vista validation; host checks run on Windows 10.
''',encoding='ascii')
    (release/'UPDATES.txt').write_text('Check for updates in the launcher. Stable is the default; prereleases are opt-in. Both download and installation require confirmation. Previous version folders remain available. r40 remains the stable checkpoint.\n',encoding='ascii')
    metadata=release/'reports/BUILD-CHECKPOINT.json';data=json.loads(metadata.read_text());data['launcher_change']='r43 icon and updater controls; r42 paint repair retained';metadata.write_text(json.dumps(data,indent=2))
with zipfile.ZipFile(baseline) as archive:
    prefix=baseline.stem+'/'
    runtime=[item for item in archive.infolist() if item.filename.startswith(prefix+'runtime/') and not item.is_dir()]
    assert all((release/item.filename.removeprefix(prefix)).read_bytes()==archive.read(item) for item in runtime)
for relative in ['IENative.exe','tools/IEUpdater.exe','tools/update-transport/curl.exe']:
    pe=PE(release/relative);opt=pe.dirs-96
    assert pe.machine==0x14c and (pe.u16(opt+40),pe.u16(opt+42))<=(6,0) and (pe.u16(opt+48),pe.u16(opt+50))<=(6,0)
    assert not any(x.startswith(('vcruntime','msvcp','api-ms-win-crt')) for x in pe.imports())
(release/'reports/r43-preservation.json').write_text(json.dumps({'runtime_files_verified':len(runtime),'all_browser_runtime_bytes_unchanged':True,'stable':'r40','icon_sha256':hashlib.sha256((release/'assets/ie.ico').read_bytes()).hexdigest(),'installer':'per-user, side-by-side versions','vista_execution_verified':False},indent=2))
manifest={'release':name,'revision':43,'target':'Windows Vista SP2 x86','files':[{'file':str(p.relative_to(release)),'size':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(release.rglob('*')) if p.is_file() and p.name!='package-manifest.json']};(release/'package-manifest.json').write_text(json.dumps(manifest,indent=2))
if args.finalize:
    iscc=root/'downloads/updater-toolchain/inno/app/ISCC.exe'
    for test in [False,True]:
        command=[str(iscc),'/DPayloadDir='+str(release),'/DOutputDir='+str(root/'dist')]
        if test:command.append('/DTestInstaller=1')
        command.append(str(root/'installer/IENative.iss'));subprocess.run(command,check=True,cwd=root)
    archive=release.with_suffix('.zip')
    if archive.exists() and not args.rebuild_unpublished:raise RuntimeError('Archive exists')
    output=archive.with_suffix('.zip.new')
    with zipfile.ZipFile(output,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(release.rglob('*')):
            if p.is_file():z.write(p,str(Path(name)/p.relative_to(release)))
    with zipfile.ZipFile(output) as z:assert z.testzip() is None
    os.replace(output,archive)
    for artifact in [archive,root/'dist/IENative-Setup-r43.exe']:
        digest=hashlib.sha256(artifact.read_bytes()).hexdigest();Path(str(artifact)+'.sha256').write_text(digest+'  '+artifact.name+'\n',encoding='ascii');print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,'sha256':digest}))
else:print(json.dumps({'staged':str(release),'browser_files_preserved':len(runtime)}))
