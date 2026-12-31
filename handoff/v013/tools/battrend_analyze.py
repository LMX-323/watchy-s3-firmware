#!/usr/bin/env python3
"""Offline TRD*.BIN reader. Never repairs/modifies the input or guesses SOC."""
import argparse,csv,json,struct,zlib
from pathlib import Path
MAGIC=0x31544c42; COMMIT=0x5a0ff0a5; SLOT=64; MAX=2048
QUALITY={0:'in-range',1:'raw-high-rail',2:'raw-low-rail',3:'raw-invalid',4:'mV-over-range',5:'charge-level-unstable',6:'mV-under-range',7:'mV-spread',8:'mV-invalid'}
END={0:'none',1:'manual',2:'usb',3:'load/guard',4:'time-invalid',5:'capacity',6:'time-limit',7:'read/write-abort',8:'known-charging',9:'calibrated-low',10:'reset'}
def parse(data):
    rows=[]; meta=None; end=None; state='missing-end'; previous=-1
    for i in range(min((len(data)+SLOT-1)//SLOT,MAX)):
        p=data[i*SLOT:(i+1)*SLOT]
        if len(p)<SLOT: state='torn-tail'; break
        if p==b'\xff'*SLOT: break
        magic,seq=struct.unpack_from('<II',p); kind,n=p[8:10]; checksum,inv,mark=struct.unpack_from('<III',p,52)
        if magic!=MAGIC or seq!=i+1 or n>40 or checksum!=zlib.crc32(p[:52]) or inv!=(~checksum&0xffffffff) or mark!=COMMIT:
            state='torn-tail';break
        q=p[12:12+n]
        if i==0:
            if kind!=1 or n!=24: state='wrong-format';break
            epoch,interval,duration,cap,nonce,nonce2=struct.unpack('<6I',q)
            if interval not in (1,5,10,15) or duration!=900 or cap!=duration//(interval*60)+1 or epoch<1700000000: state='wrong-format';break
            meta=dict(epoch=epoch,interval_min=interval,duration_s=duration,sample_capacity=cap,nonce=nonce,nonce2=nonce2);continue
        if kind==3 and n==8:
            epoch,reason=struct.unpack('<II',q)
            if meta is None or epoch<meta['epoch']+max(previous,0):state='invalid-end';break
            end=dict(epoch=epoch,reason=END.get(reason,'unknown'),reason_code=reason);state='closed';break
        if kind!=2 or n!=40 or meta is None: state='torn-tail';break
        epoch,elapsed,seq2,*adc=struct.unpack_from('<II7H',q)
        if seq2!=len(rows)+1 or elapsed!=epoch-meta['epoch'] or elapsed<0 or elapsed>=meta['duration_s'] or (rows and elapsed<=previous) or len(rows)>=meta['sample_capacity']:
            state='invalid-sequence';break
        if rows and elapsed-previous<meta['interval_min']*60:state='invalid-interval';break
        previous=elapsed;flags=q[22];charge=struct.unpack_from('<b',q,23)[0];cell=struct.unpack_from('<H',q,24)[0];awake,deep,owner=struct.unpack_from('<IIH',q,26);usb,quality=q[36:38]
        raw_min,raw_med,raw_max,mv_min,mv_med,mv_max=adc
        rows.append(dict(epoch=epoch,elapsed_s=elapsed,sequence=seq2,raw_min=raw_min,raw_med=raw_med,raw_max=raw_max,mv_min=mv_min,mv_med=mv_med,mv_max=mv_max,flags=flags,raw_valid=bool(flags&2),mv_valid=bool(flags&1),rail_suspect=bool(flags&4),high_saturated=bool(flags&2) and raw_med>=4090 and raw_med<=4095,charge_level=charge,charge_known=bool(flags&8),charging=bool(flags&16) if flags&8 else None,cell_mv=cell if cell and flags&64 and not flags&4 else None,awake_s=awake,deep_window_s=deep,owner_mask=owner,usb=usb,quality=QUALITY.get(quality,'unknown'),crc32=f'{checksum:08x}'))
    return meta,rows,end,state

def analyze(rows,meta):
    sat=[x for x in rows if x['high_saturated']];valid=[x for x in rows if x['raw_valid'] and x['mv_valid'] and not x['rail_suspect']]
    first_unsat=None;seen=False;observed_sat_s=0;interval=60*meta['interval_min'] if meta else 60
    for i,x in enumerate(rows):
        if x['high_saturated']:seen=True
        elif seen and first_unsat is None and x['raw_valid'] and not x['rail_suspect']:first_unsat=x['elapsed_s']
        if i and rows[i-1]['high_saturated'] and x['high_saturated']:
            d=x['elapsed_s']-rows[i-1]['elapsed_s']
            if 0<d<=interval+90:observed_sat_s+=d
    def rate(rs,key):
        items=[r for r in rs if r[key] is not None]
        if len(items)<2:return None
        dt=items[-1]['elapsed_s']-items[0]['elapsed_s']
        return 3600*(items[-1][key]-items[0][key])/dt if dt>0 else None
    return dict(sample_count=len(rows),high_saturated_count=len(sat),sampled_saturated_span_s=observed_sat_s,first_unsaturated_after_saturation_s=first_unsat,valid_fraction=len(valid)/len(rows) if rows else None,adc_mv_change_per_h=rate(valid,'mv_med'),calibrated_cell_mv_change_per_h=rate(valid,'cell_mv'),note='Rates from valid observed endpoint samples only; not SOC or battery capacity. Saturation span is an interval between clipped observations, not continuous proof.')

def main():
    a=argparse.ArgumentParser();a.add_argument('input',type=Path);a.add_argument('--csv',type=Path);args=a.parse_args();meta,rows,end,state=parse(args.input.read_bytes());print(json.dumps(dict(meta=meta,end=end,state=state,analysis=analyze(rows,meta)),ensure_ascii=False,indent=2))
    if args.csv:
        if args.csv.resolve()==args.input.resolve():raise SystemExit('refuse overwrite input')
        with args.csv.open('x',newline='',encoding='utf-8') as f:
            if rows:w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
if __name__=='__main__':main()

