"""Exercise packaged Back paint checks, Vista collector, and preserved choices."""
from pathlib import Path
import json,os,shutil,subprocess,threading

root=Path(__file__).resolve().parents[1];out=root/'reports/vista-back-r42-qa';out.mkdir(exist_ok=False)
package=out/'relocated-package';shutil.copytree(root/'dist/IENative-Vista-Complete-20261130-r42',package)
rows=[];server=None;thread=None
try:
    check=subprocess.run([str(package/'IENative.exe'),'--verify-ui'],cwd=package,timeout=30,creationflags=subprocess.CREATE_NO_WINDOW)
    assert check.returncode==0
    (out/'back-paint.txt').write_bytes((package/'reports/launcher-check.txt').read_bytes())
    rows.append({'case':'back-alpha-and-header','passed':True})
    server=subprocess.Popen([str(package/'tools/IELocalServer.exe'),str(package/'tests'),'18189','9'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,creationflags=subprocess.CREATE_NO_WINDOW)
    first=server.stdout.readline();assert first.startswith('LOCAL_TEST_URL='),first
    def collect():
        with (out/'server.txt').open('w') as log:
            log.write(first)
            for line in server.stdout:log.write(line)
    thread=threading.Thread(target=collect);thread.start()
    env=os.environ.copy();env['IE_NATIVE_TEST_SERVERS_READY']='1'
    collected=subprocess.run(['cmd.exe','/d','/c','Collect-IE9-Vista.cmd <nul'],cwd=package,env=env,capture_output=True,timeout=90,creationflags=subprocess.CREATE_NO_WINDOW)
    (out/'collector-console.txt').write_bytes(collected.stdout+collected.stderr);assert collected.returncode==0
    folders=list((package/'reports').glob('ie9-vista-*'));assert len(folders)==1
    graphics=(folders[0]/'graphics.txt').read_text();assert 'D2D1_FACTORY_HRESULT=0x0' in graphics and 'DWRITE_FACTORY_HRESULT=0x0' in graphics
    assert (folders[0]/'IE9-Vista-Diagnostics.txt').stat().st_size>1000
    for case in ['basic-9','basic-7','advanced-9']:
        row=json.loads((folders[0]/(case+'.txt.result.json')).read_text());assert row['verification_passed'];rows.append({'case':case,**row})
    for choice in ['6','7','7-vista','8','9']:
        report=out/f'wizard-{choice}.txt'
        run=subprocess.run([str(package/'build/Release/IENormalTest.exe'),str(package/'IENative.exe'),str(report),'--launcher='+choice],cwd=package,capture_output=True,timeout=40,creationflags=subprocess.CREATE_NO_WINDOW)
        row=json.loads(Path(str(report)+'.result.json').read_text());assert run.returncode==0 and row['verification_passed'];rows.append({'case':'wizard-'+choice,**row})
        print(json.dumps(rows[-1]),flush=True)
finally:
    if server:
        if server.poll() is None:server.terminate()
        server.wait(timeout=10)
    if thread:thread.join(timeout=10)
    if server:server.stdout.close()
    (out/'summary.json').write_text(json.dumps(rows,indent=2))
