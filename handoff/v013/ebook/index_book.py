"""Create a local read-only chapter marker sidecar for a strict UTF-8 TXT.
No book rewrite, no overwrite. Same basename + .wci (e.g. Book.txt.wci).
"""
import argparse,re,struct,zlib
from pathlib import Path
MAX=64*1024*1024
CHAPTER=re.compile(r'^[\s\u3000\ufeff]*(?:第\s*[0-9０-９零〇一二三四五六七八九十百千万萬两兩壹贰貳叁參肆伍陆陸柒捌玖拾佰仟]+\s*[章节節回卷篇部集])(?:[^\r\n]*)$')
def fnv(data):
 h=2166136261
 for b in data:h=((h^b)*16777619)&0xffffffff
 return h
def make_index(src:Path,out:Path):
 if not src.is_file() or not (0<src.stat().st_size<=MAX):raise ValueError('TXT must be 1–64 MiB')
 raw=src.read_bytes();text=raw.decode('utf-8',errors='strict')
 if '\0' in text:raise ValueError('NUL data not allowed')
 entries=[];offset=0
 for line in raw.splitlines(keepends=True):
  s=line.decode('utf-8').strip('\r\n')
  if CHAPTER.match(s) and len(s.strip())<=120:
   title=s.lstrip('\ufeff\u3000 \t').rstrip().encode('utf-8')[:95]
   title=title.decode('utf-8',errors='ignore').encode('utf-8')
   if title:entries.append((offset,title))
  offset+=len(line)
 if len(entries)>9999:raise ValueError('more than 9999 chapter markers')
 sig=fnv(raw[:64]+raw[-64:]);chars=sum(not c.isspace() and c!='\ufeff' for c in text)
 header=struct.pack('<6I',0x31494357,1,len(raw),sig,chars,len(entries))
 with out.open('xb') as f:
  f.write(header+struct.pack('<I',zlib.crc32(header)))
  for offset,title in entries:
   row=struct.pack('<I96s',offset,title)
   f.write(row+struct.pack('<I',zlib.crc32(row)))
 return len(entries),chars
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('txt',type=Path);p.add_argument('--out',type=Path);a=p.parse_args()
 print('Chapters, non-whitespace characters:',make_index(a.txt,a.out or Path(str(a.txt)+'.wci')))
