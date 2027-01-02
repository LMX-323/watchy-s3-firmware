import pathlib, tempfile, binascii
from watchy_tf import Transfer,file_info,CHUNK
import unittest

class Fake:
    def __init__(self, data):
        self.data=data;self.responses=b'';self.offset=0;self.pending=b'';self.ops=[];self.tokens=[];self.exists=False;self.stale=False;self.bad_prefix=False
    @property
    def in_waiting(self):return len(self.responses)
    def read(self,n):
        p,self.responses=self.responses[:n],self.responses[n:];return p
    def write(self,data):
        self.pending+=data
        if not self.pending.endswith(b'\n'):return len(data)
        assert self.pending.startswith(b'TF ')
        cmd=self.pending.decode().strip().split();self.pending=b'';op=cmd[1]
        self.ops.append(op)
        if op=='OPEN':ans='OPEN OK'
        elif op=='CLOSE':ans='CLOSE OK'
        elif op=='GET':self.responses+=b'TF LIST END\n';ans=f'GET {len(self.data)}'
        elif op=='READ':
            i=int(cmd[2]);b=self.data[i:i+CHUNK]
            if b:ans=f'DATA {i} {binascii.crc32(b):08x} {b.hex()}'
            else:ans=f'END {binascii.crc32(self.data):08x}'
        elif op=='PUT':ans='PUT OK';self.offset=0
        elif op=='PUTR':
            self.tokens.append(cmd[5])
            if self.exists:ans='ERR EXISTS'
            elif self.stale:ans='ERR SYNTAX/STATE'
            else:
                self.offset=17;self.check='PREFIX 17 '+f'{binascii.crc32(self.data[:17])^(1 if self.bad_prefix else 0):08x}';ans='VERIFY 0'
        elif op=='CONT':
            assert int(cmd[2])==self.offset and int(cmd[3],16)==binascii.crc32(self.data[:self.offset])
            self.check='COMMIT OK';ans='CONT OK'
        elif op=='DATA':
            i,c,b=int(cmd[2]),int(cmd[3],16),bytes.fromhex(cmd[4])
            assert i==self.offset and binascii.crc32(b)==c
            self.offset+=len(b);ans=f'ACK {self.offset}'
        elif op=='COMMIT':ans='VERIFY 0'
        elif op=='CHECK':ans=getattr(self,'check','COMMIT OK')
        elif op=='DEL':
            assert cmd[5]=='CONFIRM';assert int(cmd[3])==len(self.data);assert int(cmd[4],16)==binascii.crc32(self.data)
            self.check='DELETE OK';ans='VERIFY 0'
        elif op=='LIST':ans='ENTRY F 10 2f426f6f6b732f746573742e747874' if cmd[3]=='0' else 'LIST END'
        elif op=='ABORT':self.stale=False;ans='ABORT OK'
        else:ans='RENAME OK'
        self.responses+=b'other debug\n'+('TF '+ans+'\n').encode();return len(data)
class Test(unittest.TestCase):
    def test_transfer(self):
        data=bytes(range(256))*4
        with tempfile.TemporaryDirectory() as p:
            p=pathlib.Path(p);source=p/'a.txt';source.write_bytes(data)
            dest=p/'b.txt';serial=Fake(data);serial.stale=True;t=Transfer(serial);t.open();self.assertEqual(serial.ops[:2],['OPEN','ABORT'])
            self.assertEqual(t.put(source,'/Books/中文.txt'),file_info(source))
            self.assertEqual(t.put_resumable(source,'/Books/resume.txt'),file_info(source));self.assertEqual(len(serial.tokens[-1]),32)
            self.assertEqual(t.put_resumable(source,'/Books/resume.txt',True),file_info(source));self.assertEqual(len(serial.tokens[-1]),8)
            self.assertEqual(t.get('/Books/中文.txt',dest),file_info(source))
            self.assertEqual(dest.read_bytes(),data)
            with self.assertRaises(FileExistsError):t.get('/Books/中文.txt',dest)
            with self.assertRaises(PermissionError):t.delete('/Books/中文.txt',dest)
            self.assertEqual(t.delete('/Books/中文.txt',dest,True),file_info(source))
            self.assertEqual(list(t.list('/Books')),[('F',10,'/Books/test.txt')])
            with self.assertRaises(PermissionError):t.rename('/Books/a.txt','/Books/b.txt')
            t.close()
    def test_resume_safety(self):
        data=bytes(range(256))*4
        with tempfile.TemporaryDirectory() as p:
            source=pathlib.Path(p)/'a.txt';source.write_bytes(data)
            serial=Fake(data);serial.exists=True;t=Transfer(serial);t.open()
            self.assertEqual(t.put_resumable(source,'/Books/existing.txt'),file_info(source))
            self.assertTrue('GET' in serial.ops and 'READ' in serial.ops)
            self.assertFalse(any(x in serial.ops for x in ('CONT','DATA','COMMIT')))
            serial=Fake(data[::-1]);serial.exists=True;t=Transfer(serial);t.open()
            with self.assertRaises(FileExistsError):t.put_resumable(source,'/Books/existing.txt')
            self.assertEqual(serial.ops[-1],'ABORT');self.assertNotIn('DATA',serial.ops)
            serial=Fake(data);serial.bad_prefix=True;t=Transfer(serial);t.open()
            with self.assertRaises(RuntimeError):t.put_resumable(source,'/Books/resume.txt')
            self.assertEqual(serial.ops[-1],'ABORT');self.assertNotIn('CONT',serial.ops)
if __name__=='__main__':unittest.main()
