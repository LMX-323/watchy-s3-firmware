import binascii, json, struct, subprocess, sys, tempfile
from pathlib import Path
from read_batch import parse, HEAD
fixture=Path(sys.argv[1]).read_bytes()
with tempfile.TemporaryDirectory() as d:
    p=Path(d); session=p/'session';session.mkdir()
    for i in range(1,31):
        b=bytearray(fixture);b[12]=i;struct.pack_into('<I',b,16,(i-1)*60000);struct.pack_into('<I',b,len(b)-4,binascii.crc32(b[:-4]));(session/f'R{i:02d}.BIN').write_bytes(b)
    for i in range(1,31):assert parse(session/f'R{i:02d}.BIN')[0]['round']==i
    f=session/'R08.BIN';b=bytearray(f.read_bytes());b[HEAD.size]^=1;f.write_bytes(b)
    try:parse(f);raise AssertionError('accepted corrupt file')
    except ValueError:pass
    f=session/'R12.BIN';f.write_bytes(f.read_bytes()[:-3]);
    out=p/'private-output';subprocess.run([sys.executable,str(Path(__file__).with_name('read_batch.py')),str(session),'--output-dir',str(out)],check=True)
    manifest=json.loads((out/'manifest.json').read_text());assert len(manifest['valid'])==28 and manifest['missing']==[8,12] and len(manifest['rejected'])==2
    assert subprocess.run([sys.executable,str(Path(__file__).with_name('read_batch.py')),str(session),'--output-dir',str(out)],capture_output=True).returncode!=0
print('PASS 30 synthetic files, corrupted/torn entries rejected, no output overwrite')
