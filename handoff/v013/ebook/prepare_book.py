"""Convert a book you may use to strict UTF-8 for the Watchy TXT reader.
No download, no DRM bypass, no writes to an existing file.
"""
from pathlib import Path
import argparse,codecs
MAX=64*1024*1024
def convert(source:Path,dest:Path,encoding='auto'):
 if not source.is_file() or source.stat().st_size>MAX:
  raise ValueError('source must be a regular file <= 64 MiB')
 raw=source.read_bytes()
 candidates=([encoding] if encoding!='auto' else
             ['utf-16'] if raw.startswith((codecs.BOM_UTF16_LE,codecs.BOM_UTF16_BE)) else
             ['utf-8-sig','gb18030'])
 for enc in candidates:
  try:text=raw.decode(enc,errors='strict');break
  except UnicodeError:continue
 else:raise UnicodeError('unknown encoding; select --encoding explicitly')
 if '\x00' in text:raise ValueError('NUL bytes in decoded input')
 output=text.encode('utf-8')
 if not output or len(output)>MAX:raise ValueError('output empty or >64 MiB')
 if not dest.name.lower().endswith('.txt') or len(dest.name.encode('utf-8'))>95:raise ValueError('output name must be a TXT name of at most 95 UTF-8 bytes')
 with dest.open('xb') as f:f.write(output)
 return enc,len(output)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('dest',type=Path);p.add_argument('--encoding',default='auto')
 a=p.parse_args();print('Converted',convert(a.source,a.dest,a.encoding))
