"""Build a Vista x86 static TLS transport and extract the Vista-capable compiler.

Dependencies are pinned by SHA-256 in installer/dependencies.json. This runs on
the development host; end users need neither Python nor a compiler.
"""
from pathlib import Path
import hashlib,json,shutil,subprocess,tarfile,urllib.request,zipfile
root=Path(__file__).resolve().parents[1];base=root/'downloads/updater-toolchain';base.mkdir(parents=True,exist_ok=True)
lock=json.loads((root/'installer/dependencies.json').read_text())
for item in lock:
    path=base/item['file']
    if item['component']=='ca' and not path.exists():shutil.copy2(root/'installer/cacert.pem',path)
    if not path.exists():
        print('Downloading '+item['file'],flush=True)
        with urllib.request.urlopen(urllib.request.Request(item['url'],headers={'User-Agent':'IE-Native-build'}),timeout=90) as response:data=response.read()
        assert hashlib.sha256(data).hexdigest()==item['sha256'],item['file'];path.write_bytes(data)
    assert hashlib.sha256(path.read_bytes()).hexdigest()==item['sha256'],item['file']
    if path.name.endswith(('.tar.xz','.tar.bz2')):
        directory=base/('curl-8.23.0' if item['component']=='curl' else 'mbedtls-3.6.8')
        if not directory.exists():
            with tarfile.open(path) as archive:archive.extractall(base,filter='data')
    if item['component']=='extract' and not (base/'innoextract/innoextract.exe').exists():
        with zipfile.ZipFile(path) as archive:archive.extractall(base/'innoextract')
(root/'tools/vendor/nlohmann').mkdir(parents=True,exist_ok=True);shutil.copy2(base/'json.hpp',root/'tools/vendor/nlohmann/json.hpp')
if not (base/'inno/app/ISCC.exe').exists():subprocess.run([str(base/'innoextract/innoextract.exe'),'-s','-d',str(base/'inno'),str(base/'innosetup-6.2.2.exe')],check=True,cwd=root)
def cmake(*args):subprocess.run(['cmake',*map(str,args)],cwd=root,check=True)
common=['-G','Visual Studio 16 2019','-A','Win32','-T','v141','-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded']
prefix=base/'prefix';mbed=root/'build-update-mbedtls';curl=root/'build-update-curl'
cmake('-S',base/'mbedtls-3.6.8','-B',mbed,*common,'-DCMAKE_POLICY_DEFAULT_CMP0091=NEW','-DENABLE_PROGRAMS=OFF','-DENABLE_TESTING=OFF','-DCMAKE_INSTALL_PREFIX='+str(prefix))
cmake('--build',mbed,'--config','Release','--target','install','--parallel','6')
cmake('-S',base/'curl-8.23.0','-B',curl,*common,'-DCURL_TARGET_WINDOWS_VERSION=0x0600','-DENABLE_UNICODE=ON','-DBUILD_CURL_EXE=ON','-DBUILD_SHARED_LIBS=OFF','-DBUILD_STATIC_LIBS=ON','-DBUILD_TESTING=OFF','-DCURL_USE_MBEDTLS=ON','-DCURL_USE_SCHANNEL=OFF','-DCURL_USE_OPENSSL=OFF','-DMBEDTLS_USE_STATIC_LIBS=ON','-DMBEDTLS_INCLUDE_DIR='+str(prefix/'include'),'-DMBEDTLS_LIBRARY='+str(prefix/'lib/mbedtls.lib'),'-DMBEDX509_LIBRARY='+str(prefix/'lib/mbedx509.lib'),'-DMBEDCRYPTO_LIBRARY='+str(prefix/'lib/mbedcrypto.lib'),'-DCURL_USE_LIBPSL=OFF','-DCURL_ZLIB=OFF','-DCURL_BROTLI=OFF','-DCURL_ZSTD=OFF','-DCURL_USE_LIBSSH2=OFF','-DCURL_USE_LIBSSH=OFF','-DUSE_NGHTTP2=OFF')
cmake('--build',curl,'--config','Release','--target','curl','--parallel','6')
print('Updater dependencies ready. Build IENative and IEUpdater with v141 next.')
