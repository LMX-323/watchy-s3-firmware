#!/usr/bin/env python3
"""Local USB CDC TF manager, no network, no implicit erase or overwrite."""
import argparse
import binascii
import hashlib
import os
from pathlib import Path
import sys
import time

CHUNK=384
# HWCDC may drop a burst bigger than its RX ring before the loop drains it.
USB_SEGMENT=128
USB_GAP_SEC=.003
MAX_FILE=128*1024*1024

def hx(path):
    if not path.startswith('/') or '\x00' in path or '\n' in path or '\r' in path:
        raise ValueError('use an absolute TF path, e.g. /Books/name.txt')
    return path.encode('utf-8').hex()

def file_info(path):
    total=0; checksum=0; sha=hashlib.sha256()
    with Path(path).open('rb') as stream:
        while (part:=stream.read(65536)):
            total+=len(part); checksum=binascii.crc32(part,checksum);sha.update(part)
            if total>MAX_FILE:raise ValueError('file too large (128 MiB maximum)')
    return total,checksum,sha.hexdigest()

class Transfer:
    def __init__(self, serial, deadline=3600, segment=USB_SEGMENT):
        self.serial=serial;self.deadline=time.monotonic()+deadline;self.buf=bytearray();self.segment=segment
    def request(self, command, timeout=8, match=None):
        op=command.split(' ',1)[0]
        # Only consume a reply belonging to the current operation. Late LIST
        # END/ACK responses must never be interpreted as a GET length.
        accepted={'OPEN':('OPEN OK',),'CLOSE':('CLOSE OK',),'LIST':('ENTRY ','LIST END'),
                  'GET':('GET ',),'PUT':('PUT OK',),'PUTR':('VERIFY ',),'CONT':('CONT OK',),'COMMIT':('VERIFY ','COMMIT OK'),
                  'CHECK':('VERIFY ','PREFIX ','COMMIT OK','DELETE OK'),'DEL':('VERIFY ',),
                  'READ':('END ',),'MKDIR':('MKDIR OK',),'RENAME':('RENAME OK',),'ABORT':('ABORT OK',)}
        data=('TF '+command+'\n').encode('ascii')
        if len(data)>self.segment:
            for offset in range(0,len(data),self.segment):
                segment=data[offset:offset+self.segment]
                if self.serial.write(segment)!=len(segment):raise OSError('short serial write')
                if offset+len(segment)<len(data):time.sleep(USB_GAP_SEC)
        elif self.serial.write(data)!=len(data):raise OSError('short serial write')
        until=min(time.monotonic()+timeout,self.deadline)
        while time.monotonic()<until:
            self.buf.extend(self.serial.read(min(4096, self.serial.in_waiting or 1)))
            while b'\n' in self.buf:
                line,_,rest=self.buf.partition(b'\n');self.buf=bytearray(rest)
                if line.startswith(b'TF '):
                    s=line[3:].rstrip(b'\r').decode('ascii',errors='strict')
                    if s.startswith('ERR '):raise RuntimeError(s)
                    if match is not None:
                        if match(s):return s
                    elif any(s.startswith(v) for v in accepted.get(op,())):return s
            if len(self.buf)>4096:raise OSError('unterminated serial response')
        raise TimeoutError('No TF acknowledgment; outcome may be uncertain. Inspect by listing before retrying.')
    def open(self):
        for _ in range(8):
            try:
                if self.request('OPEN')=='OPEN OK':
                    # New explicit maintenance client: discard any abandoned in-memory
                    # mode, never its persisted part. The OS serial lock excludes peers.
                    if self.request('ABORT')!='ABORT OK':raise RuntimeError('session cleanup failed')
                    return
            except RuntimeError as e:
                if str(e)!='ERR BUSY/USB':raise
            time.sleep(1.0)
        raise RuntimeError('Connect USB, return to acknowledged Home, turn off active Bluetooth/Wi-Fi, timers and health tests.')
    def close(self):
        try:self.request('CLOSE',timeout=3)
        except (OSError,TimeoutError,RuntimeError):pass
    def list(self, directory):
        for i in range(4096):
            answer=self.request(f'LIST {hx(directory)} {i}')
            if answer=='LIST END':return
            op,kind,size,name=answer.split(' ')
            if op!='ENTRY' or kind not in ('D','F'):raise RuntimeError('invalid listing response')
            yield kind,int(size),bytes.fromhex(name).decode('utf-8')
        raise RuntimeError('Directory listing limit (4096) reached.')
    def mkdir(self, path):
        if self.request(f'MKDIR {hx(path)}')!='MKDIR OK':raise RuntimeError('mkdir failed')
    def check(self, answer, success, total):
        printed=-1
        while answer.startswith('VERIFY '):
            pos=int(answer.split()[1])
            if pos//(1024*1024)!=printed:
                printed=pos//(1024*1024);print(f'  readback {pos:,}/{total:,}',file=sys.stderr)
            answer=self.request('CHECK')
        if answer!=success:raise RuntimeError('unexpected verification result '+answer)
    def put(self, source, destination):
        source=Path(source);size,crc,sha=file_info(source)
        if self.request(f'PUT {hx(destination)} {size} {crc:08x}')!='PUT OK':raise RuntimeError('upload refused')
        pos=0;printed=-1
        try:
            with source.open('rb') as f:
                while (part:=f.read(CHUNK)):
                    cmd=f'DATA {pos} {binascii.crc32(part):08x} {part.hex()}'
                    # ACK loss is safe: same offset/length/CRC is idempotent.
                    expected=f'ACK {pos+len(part)}'
                    match=lambda s:s==expected
                    try:answer=self.request(cmd,match=match)
                    except TimeoutError:answer=self.request(cmd,match=match)
                    pos+=len(part)
                    if answer!=f'ACK {pos}':raise RuntimeError('invalid upload offset')
                    if pos//(1024*1024)!=printed:printed=pos//(1024*1024);print(f'  upload {pos:,}/{size:,}',file=sys.stderr)
            if pos!=size:raise OSError('local file changed')
            self.check(self.request('COMMIT'),'COMMIT OK',size)
        except Exception:
            # No implicit deletion of any file on card; incomplete part retained, target not overwritten.
            try:self.request('ABORT',timeout=2)
            except Exception:pass
            raise
        return size,crc,sha
    def verify_existing(self, source, destination, expected):
        """An uncertain commit may already be published. Read-only full comparison."""
        size,crc,sha=expected
        answer=self.request(f'GET {hx(destination)}')
        op,n=answer.split()
        if op!='GET' or int(n)!=size:raise FileExistsError('existing target differs in length; not overwritten')
        pos=0;remote_crc=0;remote_sha=hashlib.sha256()
        with source.open('rb') as f:
            while pos<size:
                cmd=f'READ {pos}'
                match=lambda v:v.startswith(f'DATA {pos} ')
                try:answer=self.request(cmd,match=match)
                except TimeoutError:answer=self.request(cmd,match=match)
                op,n,c,data=answer.split()
                value=bytes.fromhex(data)
                if op!='DATA' or int(n)!=pos or not value or len(value)>CHUNK or pos+len(value)>size or int(c,16)!=binascii.crc32(value):
                    raise RuntimeError('existing target readback CRC/offset mismatch')
                if f.read(len(value))!=value:raise FileExistsError('existing target differs in content; not overwritten')
                remote_crc=binascii.crc32(value,remote_crc);remote_sha.update(value);pos+=len(value)
            if f.read(1):raise OSError('local source changed')
        if self.request(f'READ {pos}')!=f'END {remote_crc:08x}' or remote_crc!=crc or remote_sha.hexdigest()!=sha:
            raise FileExistsError('existing target failed exact readback; not overwritten')
        print('  existing target is an exact verified copy; no write needed',file=sys.stderr)
        return expected
    def put_resumable(self, source, destination, legacy_token=False):
        """Repeat after reopening; full prefix CRC must match local source."""
        source=Path(source);size,crc,sha=file_info(source)
        token=hashlib.sha256((destination+'\0'+sha).encode('utf-8')).hexdigest()[:8 if legacy_token else 32]
        try:
            try:answer=self.request(f'PUTR {hx(destination)} {size} {crc:08x} {token}')
            except RuntimeError as err:
                if str(err)!='ERR EXISTS':raise
                return self.verify_existing(source,destination,(size,crc,sha))
            last=-1
            while answer.startswith('VERIFY '):
                pos=int(answer.split()[1])
                if not last<pos<=size:raise RuntimeError('invalid resume verification progress')
                last=pos;answer=self.request('CHECK')
            op,n,c=answer.split();pos=int(n);prefix=int(c,16)
            if op!='PREFIX' or not 0<=pos<=size or pos<last or not 0<=prefix<=0xffffffff:raise RuntimeError('invalid resume prefix')
            with source.open('rb') as f:
                todo=pos;verified=0
                while todo:
                    part=f.read(min(65536,todo))
                    if not part:raise OSError('local file changed')
                    verified=binascii.crc32(part,verified);todo-=len(part)
                if verified!=prefix:raise RuntimeError('existing partial does not match source prefix; no further write')
                print(f'  verified resume {pos:,}/{size:,}',file=sys.stderr)
                if self.request(f'CONT {pos} {prefix:08x}')!='CONT OK':raise RuntimeError('resume authorization failed')
                printed=pos//(1024*1024)
                while (part:=f.read(CHUNK)):
                    cmd=f'DATA {pos} {binascii.crc32(part):08x} {part.hex()}'
                    expected=f'ACK {pos+len(part)}'
                    try:self.request(cmd,match=lambda v:v==expected)
                    except TimeoutError:self.request(cmd,match=lambda v:v==expected)
                    pos+=len(part)
                    if pos//(1024*1024)!=printed:
                        printed=pos//(1024*1024);print(f'  upload {pos:,}/{size:,}',file=sys.stderr)
            if pos!=size:raise OSError('local file changed')
            self.check(self.request('COMMIT'),'COMMIT OK',size)
        except Exception:
            # On reconnect, no stale mode. An abort never deletes or truncates a part.
            try:self.request('ABORT',timeout=2)
            except Exception:pass
            raise
        return size,crc,sha
    def get(self, remote, destination):
        destination=Path(destination);part=destination.with_name(destination.name+'.watchy-part')
        if destination.exists() or part.exists():raise FileExistsError('refusing overwrite of local target or partial')
        answer=self.request(f'GET {hx(remote)}')
        op,size=answer.split();size=int(size)
        if op!='GET' or not 0<=size<=MAX_FILE:raise RuntimeError('invalid download length')
        pos=0;crc=0;sha=hashlib.sha256();printed=-1
        try:
            with part.open('xb') as f:
                while pos<size:
                    cmd=f'READ {pos}'
                    match=lambda s:s.startswith(f'DATA {pos} ')
                    try:answer=self.request(cmd,match=match)
                    except TimeoutError:answer=self.request(cmd,match=match)
                    op,n,c,data=answer.split()
                    value=bytes.fromhex(data)
                    if op!='DATA' or int(n)!=pos or not value or len(value)>CHUNK or pos+len(value)>size or int(c,16)!=binascii.crc32(value):raise RuntimeError('download CRC or offset mismatch')
                    if f.write(value)!=len(value):raise OSError('short local write')
                    pos+=len(value);crc=binascii.crc32(value,crc);sha.update(value)
                    if pos//(1024*1024)!=printed:printed=pos//(1024*1024);print(f'  download {pos:,}/{size:,}',file=sys.stderr)
                if self.request(f'READ {pos}')!=f'END {crc:08x}':raise RuntimeError('end-to-end CRC mismatch')
                f.flush();os.fsync(f.fileno())
            if file_info(part)!=(size,crc,sha.hexdigest()):raise OSError('local readback mismatch')
            # Hardlink gives atomic exclusive publication on Windows NTFS and local POSIX.
            # Keep partial intact if unsupported; never replace existing destination.
            os.link(part,destination);part.unlink()
        except Exception:
            try:self.request('ABORT',timeout=2)
            except Exception:pass
            raise
        return size,crc,sha.hexdigest()
    def delete(self, remote, archived, confirmed=False):
        if not confirmed:raise PermissionError('explicit deletion confirmation required')
        size,crc,sha=file_info(archived)
        self.check(self.request(f'DEL {hx(remote)} {size} {crc:08x} CONFIRM'),'DELETE OK',size)
        return size,crc,sha
    def rename(self, source, dest, confirmed=False):
        if not confirmed:raise PermissionError('explicit rename confirmation required')
        if self.request(f'RENAME {hx(source)} {hx(dest)} CONFIRM')!='RENAME OK':raise RuntimeError('rename not confirmed')

def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--port',required=True)
    cmds=p.add_subparsers(dest='cmd',required=True)
    for name,fields in [('list',['directory']),('mkdir',['directory']),('put',['source','destination']),('resume',['source','destination']),('get',['source','destination']),('delete',['source','archived']),('rename',['source','destination'])]:
        a=cmds.add_parser(name)
        for field in fields:a.add_argument(field)
        if name=='resume':a.add_argument('--legacy-token',action='store_true',help='resume an explicitly known old 32-bit-token part')
        if name in ('delete','rename'):a.add_argument('--confirm',action='store_true',help='explicit local confirmation for the exact selected file')
    args=p.parse_args(argv)
    if args.cmd in ('delete','rename') and not args.confirm:
        p.error('destructive command requires --confirm; delete also requires an already verified local archive file')
    try:import serial
    except ImportError:p.error('install pyserial first: python -m pip install pyserial')
    ser=serial.Serial()
    ser.port=args.port;ser.baudrate=115200;ser.dtr=False;ser.rts=False;ser.timeout=.12;ser.write_timeout=5
    ser.open()
    t=Transfer(ser)
    try:
        time.sleep(.5);ser.reset_input_buffer();t.open()
        if args.cmd=='list':
            for kind,n,f in t.list(args.directory):print(f'{kind}\t{n}\t{f}')
        elif args.cmd=='mkdir':t.mkdir(args.directory)
        elif args.cmd=='put':print('Verified upload',t.put(args.source,args.destination))
        elif args.cmd=='resume':print('Verified resumable upload',t.put_resumable(args.source,args.destination,args.legacy_token))
        elif args.cmd=='get':print('Verified archive',t.get(args.source,args.destination))
        elif args.cmd=='delete':print('Verified exact deletion',t.delete(args.source,args.archived,args.confirm))
        elif args.cmd=='rename':t.rename(args.source,args.destination,args.confirm)
    finally:t.close();ser.close()

if __name__=='__main__':main()
