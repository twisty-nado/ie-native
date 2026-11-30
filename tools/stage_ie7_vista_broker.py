"""Stage the original Vista IE7 user broker and its private native RPC proxies.

Only creates a new runtime. Never installs or registers anything in Windows.
Run after unpacking the signed Microsoft packages as data and building helpers.
"""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess
import xml.etree.ElementTree as ET
from proxy_tables import read_proxy
from pe_audit import PE

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--target',default='ie7-private-vista-broker-32')
args=parser.parse_args()
if Path(args.target).name!=args.target or not args.target.startswith('ie7-private-vista-broker-'):
    parser.error('target must be a separate ie7-private-vista-broker-* runtime')
target=root/'runtime'/args.target
if target.exists():raise RuntimeError('Refusing to replace a runtime')
sp1=root/'downloads/Windows6.0-KB936330-x86.exe'
assert hashlib.sha256(sp1.read_bytes()).hexdigest()=='dd93be99db3ce3fc9dcf24424b4736debf142e40c2f57cd5b61f6a163fb5c5ee'
sdk=Path(os.environ['ProgramFiles(x86)'])/'Windows Kits/10/bin/10.0.19041.0'
sign=sdk/'x64/signtool.exe';mt=sdk/'x86/mt.exe'
subprocess.run([str(sign),'verify','/q','/pa',str(sp1)],check=True)
broker=root/'downloads/ie7-vista-kb2898785/reconstructed-03/x86_microsoft-windows-ieuser_31bf3856ad364e35_6.0.6002.18972_none_0ee0e80ad17a4670/ieuser.exe'
catalog=root/'downloads/ie7-vista-kb2898785/payload/package_2_for_kb2898785~31bf3856ad364e35~x86~~6.0.1.0.cat'
subprocess.run([str(sign),'verify','/q','/pa','/c',str(catalog),str(broker)],check=True)
proxy=next((root/'downloads/vista-sp1/activex-proxy').rglob('actxprxy.dll'))
assert hashlib.sha256(proxy.read_bytes()).hexdigest()=='15099fc7a90b2e8d718d46e02d56026d56b3f043124c3455e79b7b44a027dd11'
factory,interfaces=read_proxy(proxy)
assert factory=='{C90250F3-4D7D-4991-9B69-A5C5BC1C2AE6}'
wanted={'{BDD751BF-D048-479D-93B7-872188C58B79}':96,'{1AC7516E-E6BB-4A69-B63F-E841904DC5A6}':10}
for iid,count in wanted.items():assert interfaces[iid]['numMethods']==count
shutil.copytree(root/'runtime/ie7-private-vista-spoof-18',target,
                ignore=shutil.ignore_patterns('*.log','*.dmp','diagnostics'))
binary=root/'build-recovery-20261129/bin'
for name in ('ole6x.dll','b7ole.dll','b7ps.dll'):shutil.copy2(binary/name,target/name)
shutil.copy2(target/'iertutil.dll',target/'i7rtutil.dll')
shutil.copy2(binary/'r7util.dll',target/'iertutil.dll')
shutil.copy2(proxy,target/'b7proxy.dll')
data=broker.read_bytes();assert data.count(b'ole32.dll\0')==1
(target/'ieuser.exe').write_bytes(data.replace(b'ole32.dll\0',b'b7ole.dll\0'))
report=root/'reports/ie7-vista-broker'/args.target;report.mkdir(exist_ok=False)
manifest=report/'browser.manifest'
subprocess.run([str(mt),'-nologo','-inputresource:'+str(target/'iexplore.exe')+';#1','-out:'+str(manifest)],check=True)
document=ET.parse(manifest);assembly=document.getroot();ns='urn:schemas-microsoft-com:asm.v1'
frame=next(e for e in assembly if e.tag.endswith('file') and e.get('name','').lower()=='ieframe.dll')
ET.SubElement(frame,'{'+ns+'}comClass',clsid='{9C7A1728-B694-427A-94A2-A1B2C60F0360}',threadingModel='Apartment')
alias='{B4E39799-05F2-4A7D-B6B3-31930A7F0727}'
file=ET.SubElement(assembly,'{'+ns+'}file',name='b7ps.dll')
ET.SubElement(file,'{'+ns+'}comClass',clsid=alias,threadingModel='Both')
for iid,count in wanted.items():
    ET.SubElement(assembly,'{'+ns+'}comInterfaceExternalProxyStub',iid=iid,name=interfaces[iid]['name'],proxyStubClsid32=alias,numMethods=str(count))
document.write(manifest,encoding='utf-8',xml_declaration=True)
for name in ('iexplore.exe','ieuser.exe'):
    subprocess.run([str(mt),'-nologo','-manifest',str(manifest),'-outputresource:'+str(target/name)+';#1'],check=True)
for p in target.glob('*'):
    if p.suffix.lower() not in ('.dll','.exe'):continue
    pe=PE(p);opt=pe.dirs-96
    assert pe.machine==0x14c and [pe.u16(opt+40),pe.u16(opt+42)]<=[6,0] and [pe.u16(opt+48),pe.u16(opt+50)]<=[6,0],p
rows=[{'file':str(p.relative_to(target)),'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(target.rglob('*')) if p.is_file()]
(report/'provenance.json').write_text(json.dumps({'runtime':str(target),'broker_source':'https://www.microsoft.com/en-us/download/details.aspx?id=41432','proxy_source':'https://www.catalog.update.microsoft.com/ScopedViewInline.aspx?updateid=482d29fe-7a9b-46cc-a77e-0af94f146ce3','native_proxy_factory':factory,'mapped_interfaces':wanted,'files':rows},indent=2))
print('Staged:',target)
