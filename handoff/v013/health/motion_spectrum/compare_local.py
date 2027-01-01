#!/usr/bin/env python3
"""Compare existing wrist results and motion-spectrum shadow replay, locally only.

Input is a private manifest of already CRC-checked, time-aligned WMS1 windows.
No hardware access, network, raw output, or modification of legacy outcomes.
"""
import argparse
import json
from pathlib import Path
import statistics
import subprocess


def main():
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument('--manifest', type=Path, required=True)
    a.add_argument('--replay', type=Path, required=True)
    a.add_argument('--output', type=Path, required=True, help='new file; never overwrite')
    args = a.parse_args()
    if args.output.exists():
        a.error('output already exists')
    manifest = json.loads(args.manifest.read_text(encoding='utf-8'))
    if not isinstance(manifest, list) or len(manifest)>256:
        a.error('expected list of at most 256 windows')
    result = []
    for i, item in enumerate(manifest, 1):
        if set(item)-{'window','old_bpm','site','reference_bpm'} or not {'window','old_bpm','site'}<=set(item):
            raise ValueError('invalid manifest entry')
        old,site,ref = item['old_bpm'],item['site'],item.get('reference_bpm')
        if site not in ('wrist','no_contact','motion_negative','finger') or type(old) is not int or (old!=0 and not 35<=old<=200):
            raise ValueError('invalid legacy result or site')
        if ref is not None and (type(ref) is not int or not 35<=ref<=200):
            raise ValueError('invalid external reference')
        source = args.manifest.parent/item['window']
        if not source.is_file() or source.stat().st_size>128*1024:
            raise ValueError('invalid bounded window file')
        with source.open('rb') as stream:
            proc = subprocess.run([str(args.replay.resolve())], stdin=stream, capture_output=True, check=True, timeout=10)
        new=json.loads(proc.stdout)
        # Both values remain separate. 0 means not reported, never a heart rate.
        result.append({'index':i,'site':site,'old_bpm':old,'new_bpm':new['bpm'],'reason':new['reason'],
                       'alignment':new['alignment'],'reference_bpm':ref})
    wrist=[r for r in result if r['site']=='wrist']
    both=[r for r in wrist if r['old_bpm'] and r['new_bpm']]
    negatives=[r for r in result if r['site'] in ('no_contact','motion_negative')]
    summary={'wrist_windows':len(wrist),'old_valid':sum(bool(r['old_bpm']) for r in wrist),
             'new_valid':sum(bool(r['new_bpm']) for r in wrist),'both_valid':len(both),
             'median_absolute_difference_bpm':statistics.median(abs(r['old_bpm']-r['new_bpm']) for r in both) if both else None,
             'negative_windows':len(negatives),'old_negative_outputs':sum(bool(r['old_bpm']) for r in negatives),
             'new_negative_outputs':sum(bool(r['new_bpm']) for r in negatives)}
    for key in ('old','new'):
        paired=[abs(r[key+'_bpm']-r['reference_bpm']) for r in wrist if r[key+'_bpm'] and r['reference_bpm'] is not None]
        summary[key+'_reference_pairs']=len(paired);summary[key+'_reference_mae_bpm']=statistics.mean(paired) if paired else None
    with args.output.open('x',encoding='utf-8') as f:
        json.dump({'summary':summary,'rounds':result},f,indent=2);f.write('\n')
    print(json.dumps(summary))

if __name__=='__main__':main()
