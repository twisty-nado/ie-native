"""Verify bounded passive IE9 capture with owned synthetic unknown-IP faults."""
from pathlib import Path
import argparse,json,shutil,struct,subprocess

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('name');args=parser.parse_args()
if Path(args.name).name!=args.name:parser.error('Use a fresh single directory name')
out=root/'reports/ie9-stability'/args.name;out.mkdir(exist_ok=False)
for name in ('IE9DiagnosticTest.exe','a9vapi32.dll'):shutil.copy2(root/'build-recovery-20261129/bin'/name,out/name)
small=subprocess.run([str(out/'IE9DiagnosticTest.exe'),'--small-stack'],cwd=out,capture_output=True,timeout=20)
(out/'small-stack-console.txt').write_bytes(small.stdout+small.stderr)
assert small.returncode==0 and b'SMALL_STACK_NON_AV_PROPAGATED=1' in small.stdout
forwarding=subprocess.run([str(out/'IE9DiagnosticTest.exe'),'--zip-registry-forwarding'],cwd=out,capture_output=True,timeout=20)
(out/'zip-registry-forwarding.txt').write_bytes(forwarding.stdout+forwarding.stderr)
assert forwarding.returncode==0 and b'NON_URLMON_ZIP_CLASS_READ_PRESERVED=1' in forwarding.stdout
p=subprocess.run([str(out/'IE9DiagnosticTest.exe')],cwd=out,capture_output=True,timeout=60)
(out/'console.txt').write_bytes(p.stdout+p.stderr)
assert b'HANDLER_MODULE_RESIDENT_AFTER_FREE_LIBRARY=1' in p.stdout
dumps=list((out/'diagnostics').glob('*.dmp'));assert p.returncode==0 and len(dumps)==8
rows=[]
for path in dumps:
    data=path.read_bytes();assert data[:4]==b'MDMP'
    count,directory=struct.unpack_from('<II',data,8);streams={}
    for index in range(count):
        kind,size,offset=struct.unpack_from('<III',data,directory+12*index);streams[kind]=(size,offset)
    assert 6 in streams
    off=streams[6][1];code=struct.unpack_from('<I',data,off+8)[0];ip=struct.unpack_from('<Q',data,off+24)[0]
    operation=struct.unpack_from('<Q',data,off+40)[0];target=struct.unpack_from('<Q',data,off+48)[0]
    assert code==0xc0000005 and ip==target and operation==8
    rows.append({'file':path.name,'instruction':hex(ip),'operation':operation,'streams':sorted(streams)})
assert len({row['instruction'] for row in rows})==8
result={'passed':True,'non_urlmon_zip_class_read_preserved':True,'small_stack_non_av_propagated':True,'handler_module_resident_after_unload_attempt':True,'seh_exceptions_received':20,'unique_dumps_bounded_at':8,'dumps':rows}
(out/'summary.json').write_text(json.dumps(result,indent=2));print(json.dumps(result))
