#!/usr/bin/env python3
"""PC management for an explicitly selected TF card folder. Listing is default.
No drive auto-discovery and no changes without --apply. No music acquisition.
"""
import argparse, os, re, shutil, wave, binascii, time
from pathlib import Path
TRACK=re.compile(r'[A-Za-z0-9_ .-]{1,43}\.(?:wav|mp3)\Z',re.I)

def safe(p: Path):
    for q in (p,*p.parents):
        if q.is_symlink() or getattr(q,'is_junction',lambda:False)():
            raise ValueError(f'links are forbidden: {q}')
    return p

def root_for(root):
    p=safe(Path(os.path.abspath(root)))
    if not p.is_dir(): raise ValueError('explicit card root must exist')
    return safe(p/'watchy_music')

def selected(root,index):
    if not 1<=index<=16: raise ValueError('playlist ID 1-16')
    return safe(root/f'{index:02d}')

def name_ok(s):
    b=s.encode('utf-8'); return 0<len(b)<48 and all(ord(c)>=32 and ord(c)!=127 for c in s)

def track_ok(s):return bool(TRACK.fullmatch(s)) and not s.startswith('.') and '..' not in s

def wav_ok(p):
    try:
        with wave.open(str(p),'rb') as f:
            return f.getnchannels() in (1,2) and f.getsampwidth()==2 and f.getframerate()==44100 and f.getnframes()>0 and f.getcomptype()=='NONE'
    except (wave.Error,EOFError,OSError):return False

def playlist_name(p):
    result=p.name
    for i in range(17):
        f=safe(p/('name.txt' if i==0 else f'name.{i:02d}.txt'))
        if not f.is_file() or f.stat().st_size>56:continue
        try:
            b=f.read_bytes()
            if i:
                if len(b)<10 or b[8:9]!=b'\n' or not re.fullmatch(rb'[0-9a-fA-F]{8}',b[:8]):continue
                if int(b[:8],16)!=binascii.crc32(b[9:]):continue
                b=b[9:]
            text=b.decode('utf-8')
            if name_ok(text):result=text
        except (UnicodeError,OSError):continue
    return result

def rename(p,name,apply=False):
    if not p.is_dir() or not name_ok(name):raise ValueError('invalid existing folder or UTF-8 label (1-47 bytes)')
    last=max([i for i in range(1,17) if safe(p/f'name.{i:02d}.txt').exists()],default=0)
    if last>=16:raise ValueError('16 immutable label updates used; archive generations offline manually')
    f=safe(p/f'name.{last+1:02d}.txt');b=name.encode('utf-8');record=f'{binascii.crc32(b):08x}\n'.encode()+b
    if not apply:return
    with f.open('xb') as stream:
        if stream.write(record)!=len(record):raise OSError('short write')
        stream.flush();os.fsync(stream.fileno())
    if f.read_bytes()!=record:raise OSError('readback mismatch')

def rename_usb(port,index,name,apply=False):
    if not re.fullmatch(r'COM[0-9]{1,4}',port,re.I) or not 1<=index<=32 or not name_ok(name):raise ValueError('valid COM port, ID 1-32 and UTF-8 label required')
    command=f'MUSIC NAME {index:02d} {name.encode().hex()}\n'.encode('ascii')
    if not apply:return
    try:import serial
    except ImportError:raise RuntimeError('install pyserial locally to use explicit USB mode')
    ser=serial.Serial()
    try:
        ser.port=port;ser.baudrate=115200;ser.timeout=.2;ser.write_timeout=2;ser.dtr=False;ser.rts=False;ser.open()
        time.sleep(.4);ser.reset_input_buffer();ser.write(command);ser.flush()
        until=time.monotonic()+5;buf=b''
        while time.monotonic()<until:
            buf+=ser.read(128)
            if b'MUSIC NAME OK' in buf:return
            if b'MUSIC NAME REJECTED' in buf:raise RuntimeError('device rejected: check idle Home, local USB, hardware verification, TF, available journal slots')
            if len(buf)>8192:buf=buf[-256:]
        raise TimeoutError('no explicit OK; inspect status before retrying, to avoid duplicate generation')
    finally:ser.close()

def add(p,src,apply=False):
    src=safe(Path(os.path.abspath(src))); dest=safe(p/src.name)
    if not p.is_dir() or not track_ok(src.name) or not src.is_file() or (src.suffix.lower()=='.wav' and not wav_ok(src)) or not src.stat().st_size:raise ValueError('need existing playlist and valid PCM WAV or nonempty MP3 with safe ASCII filename')
    if dest.exists():raise ValueError('refusing overwrite')
    if len([q for q in p.iterdir() if track_ok(q.name)])>=24:raise ValueError('24 track limit')
    if not apply:return
    try:
        with src.open('rb') as a,dest.open('xb') as b:
            shutil.copyfileobj(a,b,65536);b.flush();os.fsync(b.fileno())
    except OSError:
        # Don't remove a possibly existing unrelated file. Incomplete new file
        # remains visible for manual inspection; player rejects short WAV.
        raise

def shared_name(name):
    b=name.encode('utf8')
    return 0<len(b)<=95 and not name.startswith(('.', ' ')) and not name.endswith(('.', ' ')) and all(ord(c)>=32 and ord(c)!=127 and c not in '/\\:*?"<>|' for c in name)

def shared(root,action,index,arg,apply=False):
    root=safe(Path(os.path.abspath(root)))
    if not root.is_dir(): raise ValueError('explicit card root must exist')
    folder=safe(root/'Playlists')
    if action=='shared-list':
        if folder.is_dir():
            for path in sorted(folder.iterdir(),key=lambda x:x.name.casefold()):
                if path.suffix.casefold()=='.m3u8' and shared_name(path.stem) and safe(path).is_file():print(path.name)
        return
    if not index or not 1<=index<=32:raise ValueError('shared numeric ID 1–32')
    p=safe(folder/f'{index:02d}.m3u8')
    if action=='shared-create':
        if p.exists():raise ValueError('playlist exists; refusing overwrite')
        if apply:
            folder.mkdir(exist_ok=True)
            with p.open('xb') as f:f.write(b'#EXTM3U\n');f.flush();os.fsync(f.fileno())
    else:
        if not p.is_file() or not shared_name(arg or ''):raise ValueError('existing numeric M3U8 and valid filename required')
        dest=safe(folder/(arg+'.m3u8'))
        if dest==p:return
        if dest.exists():raise ValueError('refusing overwrite')
        if apply:p.rename(dest)
    print('Applied' if apply else 'DRY RUN (add --apply to perform changes)')

def main(argv=None):
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('root',help='TF root or explicit staging folder, e.g. D:/')
    a.add_argument('action',nargs='?',choices=('list','create','rename','add','usb-rename','shared-list','shared-create','shared-rename'),default='list')
    a.add_argument('id',type=int,nargs='?');a.add_argument('arg',nargs='?');a.add_argument('--apply',action='store_true')
    args=a.parse_args(argv)
    if args.action.startswith('shared-'):
        shared(args.root,args.action,args.id,args.arg,args.apply);return
    if args.action=='usb-rename':
        rename_usb(args.root,args.id or 0,args.arg or '',args.apply)
        print('Applied' if args.apply else 'DRY RUN (add --apply to perform changes)');return
    root=root_for(args.root)
    if args.action=='list':
       for i in range(1,17):
          p=selected(root,i)
          if p.is_dir():print(f'{i:02d}\t{playlist_name(p)}\t{sum(track_ok(q.name) and q.is_file() for q in p.iterdir())} tracks')
       return
    if args.id is None:a.error('provide playlist ID')
    p=selected(root,args.id)
    if args.action=='create':
       if p.exists():raise ValueError('playlist exists, refusing overwrite')
       if args.apply:root.mkdir(exist_ok=True);p.mkdir()
    elif args.action=='rename':rename(p,args.arg or '',args.apply)
    elif args.action=='add':add(p,args.arg or '',args.apply)
    print('Applied' if args.apply else 'DRY RUN (add --apply to perform changes)')
if __name__=='__main__':main()
