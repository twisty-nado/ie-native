"""Extract complete embedded CABs as data from an already verified package."""
from pathlib import Path
import argparse,mmap,struct

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('source',type=Path)
parser.add_argument('target',type=Path)
parser.add_argument('--list-only',action='store_true')
args=parser.parse_args()
if not args.list_only:args.target.mkdir(parents=True,exist_ok=False)
with args.source.open('rb') as source,mmap.mmap(source.fileno(),0,access=mmap.ACCESS_READ) as data:
    start=count=0
    while True:
        offset=data.find(b'MSCF\0\0\0\0',start)
        if offset<0:break
        size=struct.unpack_from('<I',data,offset+8)[0]
        files_offset=struct.unpack_from('<I',data,offset+16)[0]
        valid=(36<=size<=len(data)-offset and 36<=files_offset<size and data[offset+24:offset+26]==b'\x03\x01')
        if valid:
            path=args.target/('part-%02d.cab'%count)
            if not args.list_only:path.write_bytes(data[offset:offset+size])
            print(path,'offset',offset,'size',size)
            count+=1;start=offset+size
        else:start=offset+8
    if not count:raise RuntimeError('No complete CAB header found')
