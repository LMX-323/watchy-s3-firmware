import json,subprocess,tempfile,pathlib,csv
HERE=pathlib.Path(__file__).resolve().parents[1];CLI=HERE/'tools/batlog_analyze.py'
import sys;sys.path.insert(0,str(HERE/'tools'));from batlog_analyze import HEADER
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d)/'synthetic.csv';t=1798559160
 rows=[]
 for i,mv in enumerate([3134,3134,3134,2700,2660,2640]):
  rail=i<3;rows.append([t+i*60,mv,mv,mv,4095 if rail else 2000,4095 if rail else 2001,4095 if rail else 2002,0 if rail else 1,1,int(rail),1,0,0,0,0,i*2,i*58,0,'ordinary-sleep',1])
 with p.open('w',newline='') as f:w=csv.writer(f);w.writerow(HEADER);w.writerows(rows)
 def run(*args):return json.loads(subprocess.check_output([sys.executable,str(CLI),str(p),*args],text=True))
 r=run('--cal-points','2000','3200','2800','4100','2400','3650');assert r['rows']==6 and r['usable_voltage_rows']==3 and r['plateau_warning'] and r['independent_linear_review']['fit_ok'] and not r['soc_known'] and not r['independent_linear_review']['applied']
 assert r['longest_contiguous_valid_segment']['elapsed_min']==2 and r['excluded_rows_by_reason_overlapping']['rail_suspect']==3
 q=run('--cal-points','2000','3200','3134','4200','2500','3650');assert not q['independent_linear_review']['fit_ok']
 current=pathlib.Path(d)/'current.csv';current.write_text('epoch,battery_ma\n'+''.join(f'{t+i*60},20\n' for i in range(6)));q=run('--current-csv',str(current));assert abs(q['externally_measured_charge_passed_mah']-2/3)<1e-6 and not q['capacity_known']
 p.write_text('prefix\nBATLOG_CSV_BEGIN\n'+p.read_text()+'BATLOG_CSV_END\nsuffix\n');assert run()['rows']==6
 p.write_text(p.read_text()+p.read_text());result=subprocess.run([sys.executable,str(CLI),str(p)],capture_output=True);assert result.returncode==2
 # CPU profile reuses the same raw CSV with a distinct one-minute profile.
 for row in rows:row[-2]='cpu-test'
 with p.open('w',newline='') as g:w=csv.writer(g);w.writerow(HEADER);w.writerows(rows)
 assert run()['profile']=='cpu-test' and not run()['soc_known']
 rows[0][-1]=5
 with p.open('w',newline='') as g:w=csv.writer(g);w.writerow(HEADER);w.writerows(rows)
 assert subprocess.run([sys.executable,str(CLI),str(p)],capture_output=True).returncode==2
 print('PASS offline mixed valid/rail plateau, third-point fit rejection, measured current partial integration, serial extraction and concatenation rejection')
