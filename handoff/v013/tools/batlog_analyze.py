#!/usr/bin/env python3
"""Local-only Watchy-S3 BAT LOG quality report. No writes to firmware, no network.
A time coordinate is not SOC. Optional independent current measurements can
integrate charge passed over the recorded interval, not actual full capacity.
"""
import argparse,csv,json,statistics,sys
from pathlib import Path
HEADER='epoch,adc_mv_min,adc_mv_median,adc_mv_max,raw12_min,raw12_median,raw12_max,mv_valid,raw_valid,rail_suspect,charge_level,charge_known,charging,usb_blocked,calibrated_cell_mv,awake_s,deep_window_s,owner_mask,profile,interval_min'.split(',')

def parse(path):
 text=path.read_text(encoding='utf-8-sig');lines=text.splitlines()
 if 'BATLOG_CSV_BEGIN' in lines or 'BATLOG_CSV_END' in lines:
  if lines.count('BATLOG_CSV_BEGIN')!=1 or lines.count('BATLOG_CSV_END')!=1:raise ValueError('one complete export required; do not concatenate experiments')
  a=lines.index('BATLOG_CSV_BEGIN');b=lines.index('BATLOG_CSV_END');lines=lines[a+1:b]
 reader=csv.DictReader(lines)
 if reader.fieldnames!=HEADER:raise ValueError('unexpected schema or incomplete CSV')
 rows=[]
 for raw in reader:
  if None in raw or any(v is None for v in raw.values()):raise ValueError('incomplete row')
  r={k:(v if k=='profile' else int(v)) for k,v in raw.items()}
  if r['profile'] not in ('ordinary-sleep','idle-awake','cpu-test') or r['interval_min'] not in (1,5,15) or (r['profile']=='cpu-test' and r['interval_min']!=1):raise ValueError('profile unknown')
  if not 1735689600<=r['epoch']<4102444800 or (rows and (r['epoch']<=rows[-1]['epoch'] or r['profile']!=rows[-1]['profile'] or r['interval_min']!=rows[-1]['interval_min'])):raise ValueError('nonmonotonic time or mixed profiles')
  if r['charge_level'] not in (-1,0,1) or any(r[k] not in (0,1) for k in ('mv_valid','raw_valid','rail_suspect','charge_known','charging','usb_blocked')):raise ValueError('invalid flags')
  if any(r[k]<0 or r[k]>65535 for k in HEADER[1:7]) or not r['adc_mv_min']<=r['adc_mv_median']<=r['adc_mv_max'] or not r['raw12_min']<=r['raw12_median']<=r['raw12_max']:raise ValueError('invalid ADC ranges')
  if any(r[k]<0 for k in ('awake_s','deep_window_s','owner_mask','calibrated_cell_mv')):raise ValueError('negative measurement')
  if len(rows)>=48:raise ValueError('more than one bounded session')
  rows.append(r)
 if not rows:raise ValueError('empty log')
 return rows

def fit(v,charge):
 al,vl,ah,vh,ac,vc=v
 if charge not in (-1,0,1) or not (150<=al<ac<ah<=3000 and 3000<=vl<vc<vh<=4450 and vl>=al and vh>=ah and vc>=ac and ah-al>=100 and vh-vl>=300):return {'fit_ok':False,'reason':'invalid independent range/span; no extrapolation or saturation fit','applied':False}
 slope=(vh-vl)/(ah-al);intercept=vl-slope*al;predicted=intercept+slope*ac;residual=vc-predicted
 ok=abs(residual)<=50;ready=ok and vl<=3800 and vh>=3950 and charge in (0,1)
 return {'fit_ok':ok,'ui_candidate':ready,'slope':slope,'intercept_mv':intercept,'check_predicted_mv':predicted,'check_residual_mv':residual,'validated_adc_range_mv':[al,ah],'charge_level_declared':charge,'applied':False,'reason':'candidate only, never applied' if ok else 'independent check failed'}

def measured_current(path,start,end):
 rows=[]
 with path.open(newline='',encoding='utf-8-sig') as f:
  reader=csv.DictReader(f)
  if reader.fieldnames!=['epoch','battery_ma']:raise ValueError('current schema epoch,battery_ma; positive actual battery discharge only, not USB power')
  for r in reader:
   t=int(r['epoch']);ma=float(r['battery_ma'])
   if not 0<=ma<1000 or (rows and t<=rows[-1][0]):raise ValueError('current invalid or nonmonotonic')
   rows.append((t,ma))
 if len(rows)<2 or rows[0][0]>start or rows[-1][0]<end:raise ValueError('current measurements must cover observed valid interval')
 if any(b[0]-a[0]>60 for a,b in zip(rows,rows[1:]) if a[0]<end and b[0]>start):raise ValueError('current gaps >60s; do not integrate')
 charge=0.0
 for (ta,ia),(tb,ib) in zip(rows,rows[1:]):
  lo=max(start,ta);hi=min(end,tb)
  if lo>=hi:continue
  x=ia+(ib-ia)*(lo-ta)/(tb-ta);y=ia+(ib-ia)*(hi-ta)/(tb-ta);charge+=(x+y)/2*(hi-lo)/3600
 return charge

def report(rows):
 good=[];reason_counts={};segments=[];run=[];plateau=longest=0;previous=None
 for r in rows:
  reason=[];lo,md,hi=(r['adc_mv_min'],r['adc_mv_median'],r['adc_mv_max']);rl,rm,rh=(r['raw12_min'],r['raw12_median'],r['raw12_max'])
  rail=bool(r['rail_suspect'] or (rh<=4095 and (rh>=4090 or rl<=5)))
  if r['usb_blocked'] or r['charging']:reason.append('usb_or_known_charging')
  if r['owner_mask']!=0:reason.append('owner_load')
  if not r['mv_valid'] or not (150<=lo<=md<=hi<=3000 and hi-lo<=80):reason.append('mv_out_of_range_or_unstable')
  if not r['raw_valid'] or rh>4095:reason.append('raw_invalid')
  if rail:reason.append('rail_suspect')
  if previous is not None and abs(md-previous)<=2:plateau+=1
  else:plateau=1
  longest=max(longest,plateau);previous=md
  if reason:
   for why in reason:reason_counts[why]=reason_counts.get(why,0)+1
   if run:segments.append(run);run=[]
  else:
   good.append(r)
   if run and r['epoch']-run[-1]['epoch']>max(2*r['interval_min']*60, r['interval_min']*60+90):segments.append(run);run=[]
   run.append(r)
 if run:segments.append(run)
 best=max(segments,key=lambda z:z[-1]['epoch']-z[0]['epoch'],default=[])
 out={'rows':len(rows),'profile':rows[0]['profile'],'interval_min':rows[0]['interval_min'],'observed_span_min':(rows[-1]['epoch']-rows[0]['epoch'])/60,'usable_voltage_rows':len(good),'excluded_rows_by_reason_overlapping':reason_counts,'longest_mv_plateau_samples_at_2mv':longest,'plateau_warning':longest>=3,'unknown_charge_rows':sum(not r['charge_known'] for r in rows),'rtc_only_data':True,'soc_known':False,'capacity_known':False,'warnings':['USB host absence does not prove physical unplugging or no wall charging; confirm operator procedure.','Plateau/rail indicates possible clipping, not a full battery. ADC mV is not terminal voltage without independently verified board divider.','A time fraction of a partial run is not SOC or capacity, and constant load itself was not measured.']}
 if any(b['awake_s']<a['awake_s'] or b['deep_window_s']<a['deep_window_s'] for a,b in zip(rows,rows[1:])):out['warnings'].append('Power-ledger counters reset or decreased; workload timing not continuous.')
 if len(best)>=2:
  start,end=best[0]['epoch'],best[-1]['epoch'];duration=end-start;first,last=best[0]['adc_mv_median'],best[-1]['adc_mv_median']
  out['longest_contiguous_valid_segment']={'start_epoch':start,'end_epoch':end,'samples':len(best),'elapsed_min':duration/60,'median_start_mv':first,'median_end_mv':last,'observed_slope_mv_per_h':(last-first)*3600/duration,'observed_time_coordinate_only':[{'fraction_of_valid_segment':round((r['epoch']-start)/duration,4),'adc_mv':r['adc_mv_median']} for r in best]}
 else:out['warnings'].append('Insufficient valid contiguous voltage points; no curve fit. Collect safe independent points first.')
 return out

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('input',type=Path);p.add_argument('--cal-points',nargs=6,type=int,metavar=('ADC_LOW','CELL_LOW','ADC_HIGH','CELL_HIGH','ADC_CHECK','CELL_CHECK'));p.add_argument('--charge-level',type=int,choices=(-1,0,1),default=-1);p.add_argument('--current-csv',type=Path,help='actual external battery current data only, epoch,battery_ma')
 a=p.parse_args()
 try:
  rows=parse(a.input);r=report(rows)
  if a.cal_points:r['independent_linear_review']=fit(a.cal_points,a.charge_level)
  if a.current_csv:
   segment=r.get('longest_contiguous_valid_segment')
   if not segment:raise ValueError('no valid contiguous interval to integrate')
   r['externally_measured_charge_passed_mah']=measured_current(a.current_csv,segment['start_epoch'],segment['end_epoch'])
   r['warnings'].append('External current integral represents charge passed over this valid partial interval, NOT total cell capacity or remaining SOC.')
  print(json.dumps(r,indent=2,ensure_ascii=False))
 except (OSError,ValueError,TypeError) as e:print(f'BAT LOG analyze rejected: {e}',file=sys.stderr);return 2
 return 0
if __name__=='__main__':raise SystemExit(main())
