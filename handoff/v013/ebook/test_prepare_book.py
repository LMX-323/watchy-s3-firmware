from pathlib import Path
from tempfile import TemporaryDirectory
from prepare_book import convert
with TemporaryDirectory() as d:
 p=Path(d);s=p/'book.txt';dest=p/'out.txt';s.write_bytes('你好，书。'.encode('gb18030'))
 assert convert(s,dest)[0]=='gb18030' and dest.read_text(encoding='utf-8')=='你好，书。'
 try:convert(s,dest)
 except FileExistsError:pass
 else:raise AssertionError('overwrites')
 assert dest.read_text(encoding='utf-8')=='你好，书。'
 print('PC conversion GB18030 + no overwrite PASS')
