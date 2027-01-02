from pathlib import Path
from tempfile import TemporaryDirectory
from index_book import make_index,fnv
import struct,zlib
with TemporaryDirectory() as d:
 p=Path(d)/'synthetic.txt';p.write_text('开头\n'+''.join(f'第{i}章 目录测试{i}\n合成正文。\n\n' for i in range(1,167)),encoding='utf-8')
 raw=p.read_bytes();idx=Path(str(p)+'.wci')
 count,n=make_index(p,idx);assert count==166 and n>0
 data=idx.read_bytes();m,v,size,sig,chars,num,crc=struct.unpack('<7I',data[:28]);assert m==0x31494357 and v==1 and size==len(raw) and sig==fnv(raw[:64]+raw[-64:]) and num==166 and crc==zlib.crc32(data[:24])
 prev=-1
 for j in range(num):
  row=data[28+j*104:28+(j+1)*104];off,title,cs=struct.unpack('<I96sI',row);assert off>prev and zlib.crc32(row[:100])==cs and raw[off:].startswith(title.split(b'\0')[0]);prev=off
 try:make_index(p,idx)
 except FileExistsError:pass
 else:raise AssertionError('index overwrites existing file')
 assert p.read_bytes()==raw
 print('PC index numbering, offsets, CRC and exclusive create PASS')
