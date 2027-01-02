import pathlib, tempfile, binascii
from watchy_tf import Transfer,file_info,CHUNK
import unittest

class Fake:
    def __init__(self, data):
        self.data=data;self.responses=b'';self.offset=0;self.pending=b''
    @property
    def in_waiting(self):return len(self.responses)
    def read(self,n):
        p,self.responses=self.responses[:n],self.responses[n:];return p
    def write(self,data):
        self.pending+=data
        if not self.pending.endswith(b'\n'):return len(data)
        assert self.pending.startswith(b'TF ')
        cmd=self.pending.decode().strip().split();self.pending=b'';op=cmd[1]
        if op=='OPEN':ans='OPEN OK'
        elif op=='CLOSE':ans='CLOSE OK'
        elif op=='GET':self.responses+=b'TF LIST END\n';ans=f'GET {len(self.data)}'
        elif op=='READ':
            i=int(cmd[2]);b=self.data[i:i+CHUNK]
            if b:ans=f'DATA {i} {binascii.crc32(b):08x} {b.hex()}'
            else:ans=f'END {binascii.crc32(self.data):08x}'
        elif op=='PUT':ans='PUT OK';self.offset=0
        elif op=='PUTR':self.offset=17;self.check='PREFIX 17 '+f'{binascii.crc32(self.data[:17]):08x}';ans='VERIFY 0'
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
        elif op=='ABORT':ans='ABORT OK'
        else:ans='RENAME OK'
        self.responses+=b'other debug\n'+('TF '+ans+'\n').encode();return len(data)
class Test(unittest.TestCase):
    def test_transfer(self):
        data=bytes(range(256))*4
        with tempfile.TemporaryDirectory() as p:
            p=pathlib.Path(p);source=p/'a.txt';source.write_bytes(data)
            dest=p/'b.txt';serial=Fake(data);t=Transfer(serial);t.open()
            self.assertEqual(t.put(source,'/Books/中文.txt'),file_info(source))
            self.assertEqual(t.put_resumable(source,'/Books/resume.txt'),file_info(source))
            self.assertEqual(t.get('/Books/中文.txt',dest),file_info(source))
            self.assertEqual(dest.read_bytes(),data)
            with self.assertRaises(FileExistsError):t.get('/Books/中文.txt',dest)
            with self.assertRaises(PermissionError):t.delete('/Books/中文.txt',dest)
            self.assertEqual(t.delete('/Books/中文.txt',dest,True),file_info(source))
            self.assertEqual(list(t.list('/Books')),[('F',10,'/Books/test.txt')])
            with self.assertRaises(PermissionError):t.rename('/Books/a.txt','/Books/b.txt')
            t.close()
if __name__=='__main__':unittest.main()
