#!/usr/bin/env python3
"""Local-only PPG batch integrity verification and replay JSON conversion."""
import argparse, binascii, json, os, struct, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'tools'))
from watchy_ppg_capture import validate, validate_motion, ROW_FIELDS, MOTION_ROW_FIELDS
HEAD=struct.Struct('<8sIBBHIQ7H6B6H');ROW=struct.Struct('<IIHHHBBBB');MOTION=struct.Struct('<hhhHH')

def parse(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size>26000:raise ValueError('not a bounded file')
    b=path.read_bytes()
    if len(b)<HEAD.size+4 or binascii.crc32(b[:-4])!=struct.unpack_from('<I',b,len(b)-4)[0]:raise ValueError('CRC/length failure')
    magic,session,roundno,label,elapsed,batch_elapsed,utc,count,mc,accepted,longest,resets,bpm,ratio,failure,quality,stage,timing,restarts,flags,missing,invalid,duplicate,nonmonotonic,gaps,max_gap=HEAD.unpack_from(b)
    if magic!=b'WPPGB01\x00' or not session or not 1<=roundno<=30 or label!=1 or count>1024 or mc>512 or not flags&8 or flags&~15:raise ValueError('invalid header')
    if elapsed>20500 or batch_elapsed>=1800000 or len(b)!=HEAD.size+count*ROW.size+mc*MOTION.size+4:raise ValueError('invalid record bounds')
    if abs(batch_elapsed-(roundno-1)*60000)>3000:raise ValueError('invalid round timing')
    meta=dict(schema=1,count=count,label=label,elapsed_ms=elapsed,accepted=accepted,longest=longest,resets=resets,bpm=bpm,ratio_milli=ratio,failure=failure,quality=quality,stage=stage,timing=timing,settling_restarts=restarts,quiet=int(bool(flags&1)),truncated=int(bool(flags&2)),shutdown_verified=1)
    rows=[dict(zip(ROW_FIELDS,(i,*ROW.unpack_from(b,HEAD.size+i*ROW.size)))) for i in range(count)]
    start=HEAD.size+count*ROW.size
    motion=dict(metadata=dict(schema=1,count=mc,missing=missing,invalid_time=invalid,duplicate=duplicate,nonmonotonic=nonmonotonic,gaps=gaps,max_gap_ms=max_gap,truncated=int(bool(flags&4))),rows=[dict(zip(MOTION_ROW_FIELDS,(i,*MOTION.unpack_from(b,start+i*MOTION.size)))) for i in range(mc)])
    validate(meta,rows);validate_motion(motion,elapsed)
    return dict(session=f'{session:08x}',round=roundno,start_ms=batch_elapsed,utc=utc),dict(metadata=meta,rows=rows,motion=motion)

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('session_folder',type=Path);a.add_argument('--output-dir',type=Path,required=True);args=a.parse_args()
    folder=args.session_folder
    if not folder.is_dir() or folder.is_symlink():raise SystemExit('select a real session folder')
    if args.output_dir.exists():raise SystemExit('output folder must be new; no overwrite')
    results=[];rejected=[];ids=set();seen=set()
    for i in range(1,31):
        p=folder/f'R{i:02d}.BIN'
        if not p.exists():continue
        try:
            h,obj=parse(p)
            if h['round']!=i or h['round'] in seen or (ids and h['session'] not in ids):raise ValueError('round/session mismatch')
            seen.add(i);ids.add(h['session']);results.append((h,obj))
        except (OSError,ValueError,struct.error) as e:rejected.append({'file':p.name,'error':str(e)})
    args.output_dir.mkdir(parents=False,exist_ok=False)
    for h,obj in results:
        with (args.output_dir/f"round-{h['round']:02d}.json").open('x',encoding='utf8') as f:json.dump(obj,f,ensure_ascii=False)
    with (args.output_dir/'manifest.json').open('x',encoding='utf8') as f:json.dump({'valid':[h for h,_ in results],'missing':[i for i in range(1,31) if i not in seen],'rejected':rejected},f,ensure_ascii=False,indent=2)
    print(f'Valid integrity-checked rounds: {len(results)}/30; rejected: {len(rejected)}; local output only')
if __name__=='__main__':main()
