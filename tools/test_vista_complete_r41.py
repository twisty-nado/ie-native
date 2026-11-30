"""Validate the actual clean-package batch runner and launcher on the dev host."""
from pathlib import Path
import json, os, shutil, subprocess, sys, threading

root=Path(__file__).resolve().parents[1]
source=root/'dist/IENative-Vista-Complete-20261130-r41'
out=root/'reports/vista-clean-r41-qa'/sys.argv[1];resume='--resume' in sys.argv
if not resume:out.mkdir(parents=True,exist_ok=False)
package=out/'relocated-package'
if not resume:shutil.copytree(source,package)
starter=package/'Start-local-tests.cmd'
text=starter.read_text()
assert 'IE_NATIVE_TEST_SERVERS_READY' in text
servers=[];threads=[];rows=[]
try:
    for version in (() if resume else (7,8,9)):
        server=subprocess.Popen([str(package/'tools/IELocalServer.exe'),str(package/'tests'),str(18180+version),str(version)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,creationflags=subprocess.CREATE_NO_WINDOW)
        servers.append(server);first=server.stdout.readline()
        assert first.startswith('LOCAL_TEST_URL='),first
        def collect(process=server,line=first,version=version):
            with (out/f'server-{version}.txt').open('w') as log:
                log.write(line)
                for text in process.stdout:log.write(text)
        thread=threading.Thread(target=collect);thread.start();threads.append(thread)
    env=os.environ.copy();env['IE_NATIVE_TEST_SERVERS_READY']='1'
    if not resume:
        run=subprocess.run(['cmd.exe','/d','/c','Run-Vista-checks.cmd <nul'],cwd=package,env=env,capture_output=True,timeout=300,creationflags=subprocess.CREATE_NO_WINDOW)
        (out/'combined-runner-console.txt').write_bytes(run.stdout+run.stderr)
        (out/'combined-exit-code.json').write_text(json.dumps({'exit_code':run.returncode}))
    report_dirs=list((package/'reports').glob('vista-check-*'));assert len(report_dirs)==1,report_dirs
    results=list(report_dirs[0].glob('*.txt.result.json'))
    for result in sorted(results):
        row=json.loads(result.read_text());row['case']=result.name.removesuffix('.txt.result.json');rows.append(row);print(json.dumps(row),flush=True)
    assert len(rows)==17 and all(row['verification_passed'] for row in rows),len(rows)
    if not resume:assert run.returncode==0,run.returncode
    summary=(report_dirs[0]/'summary.txt').read_text();assert len(summary.splitlines())==17 and all(line.rstrip().endswith('exit=0') for line in summary.splitlines()),summary
    for choice in ('6','7','7-vista','8','9'):
        report=out/f'wizard-{choice}.txt'
        if report.exists():raise RuntimeError('Refusing to overwrite existing wizard evidence')
        check=subprocess.run([str(package/'build/Release/IENormalTest.exe'),str(package/'IENative.exe'),str(report),'--launcher='+choice],cwd=package,capture_output=True,timeout=40,creationflags=subprocess.CREATE_NO_WINDOW)
        (out/f'wizard-{choice}-console.txt').write_bytes(check.stdout+check.stderr)
        row=json.loads(Path(str(report)+'.result.json').read_text());row.update(case='wizard-'+choice,exit_code=check.returncode);rows.append(row);print(json.dumps(row),flush=True)
        assert check.returncode==0 and row['verification_passed']
finally:
    for server in servers:
        if server.poll() is None:server.terminate()
        server.wait(timeout=10)
    for thread in threads:thread.join(timeout=10)
    for server in servers:server.stdout.close()
    (out/'summary.json').write_text(json.dumps(rows,indent=2))
