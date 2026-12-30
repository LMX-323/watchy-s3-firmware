#!/usr/bin/env python3
"""Replay both actual C++ StepEstimator profiles. External reference traces are
not shipped. Public source: https://github.com/gfwilliams/step-count (d4b015c09483ff671f5b3998b2aefdfe67ac27e6).
Office file is optional authorized local capture, never emitted or bundled.
"""
import argparse,csv,math,subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--public-dir',type=Path);parser.add_argument('--office',type=Path);args=parser.parse_args()
PROGRAM=r'''#include "step_estimator.hpp"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cassert>
struct S{unsigned t;short x,y,z;};
int main(int argc,char**argv){assert(argc==2);unsigned t;int x,y,z;std::vector<S> rows;while(scanf("%u %d %d %d",&t,&x,&y,&z)==4){assert(x>=-32768&&x<=32767&&y>=-32768&&y<=32767&&z>=-32768&&z<=32767);rows.push_back({t,(short)x,(short)y,(short)z});}const unsigned n=atoi(argv[1]);assert(n&&n<=rows.size());for(bool adaptive:{false,true}){unsigned full=0,worst=0;for(unsigned i=0;i<n;++i){lab::StepEstimator a;a.selectExperimental(adaptive);unsigned c=0;for(unsigned j=i;j<rows.size();++j){auto s=rows[j];c+=a.sample(s.t,s.x,s.y,s.z);}if(!i)full=c;if(c>worst)worst=c;}printf("%u %u\n",full,worst);}}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'runner.cpp').write_text(PROGRAM);exe=p/'run';obj=p/'step.o'
 subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'steps'),'-c',str(root/'steps/aos_step_detect.c'),'-o',str(obj)],check=True)
 subprocess.run(['c++','-std=c++11','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'steps'),'-I'+str(root/'Zhiyu'),str(p/'runner.cpp'),str(obj),'-lm','-o',str(exe)],check=True)
 def run(data,starts=1):
  out=subprocess.check_output([str(exe),str(starts)],input=''.join(f'{t} {x} {y} {z}\n' for t,x,y,z in data),text=True);return [tuple(map(int,l.split())) for l in out.splitlines()]
 def synthetic(n,period=.58,weak=.55):
  peaks=[(1+i*period,.27*(1 if i%2==0 else weak)) for i in range(n)];rows=[]
  for j in range(int((3+n*period)/.04)):
   t=j*.04;v=1+sum(a*math.exp(-((t-q)/(.13*period/.55))**2)-.4*a*math.exp(-((t-q-.22*period/.55)/(.15*period/.55))**2) for q,a in peaks);rows.append((j*40,0,0,round(v*1000)))
  return rows
 for n in [4,6,8,12,30]:
  result=run(synthetic(n));print('synthetic 25Hz',n,result);assert all(r[0]<=n+1 for r in result)
 static=run([(i*40,0,0,1000) for i in range(1500)]);assert static==[(0,0),(0,0)]
 for name,period,weak in [('slow',.85,.5),('weak',.58,.25),('fast',.41,.65)]:
  result=run(synthetic(30,period,weak));print('synthetic 25Hz',name,result);assert all(r[0]<=32 for r in result)
 d=synthetic(30);print('synthetic drop',run([r for i,r in enumerate(d) if i%5!=4]));print('synthetic gap',run([r for r in d if not 7000<=r[0]<7320]));
 if args.public_dir:
  truth={**{f'100{("_"+str(i)) if i else ""}.csv':100 for i in range(8)},'HughB-walk-1834.csv':1834,'HughB-walk-2331.csv':2331,'HughB-walk-2350.csv':2350,'HughB-walk-6605.csv':6605,'HughB-walk-a3070-b3046.csv':3070,'HughB-walk-a10021-b10248.csv':10021,'HughB-drive-29min-0.csv':0,'HughB-drive-36min-0.csv':0,'HughB-drive-a3-b136.csv':3,'HughB-drive-18.csv':18,'HughB-work-0.csv':0,'HughB-work-66.csv':66,'HughB-general-a260-b573.csv':260,'HughB-housework-a958-b2658.csv':958,'HughB-mixed-390.csv':390,'MrPloppy-stationary-0.csv':0,'HughB-static-0.csv':0,'HughB-nosteps1.csv':0,'HughB-nosteps2.csv':0,'HughB-nosteps3.csv':0}
  errs=[[],[]];print('public,reference,legacy,prominence (native timestamps, 8192 counts/g converted to integer mg)')
  for name,y in truth.items():
   with (args.public_dir/name).open() as f:
    rows=[(int(t),*(int(int(k)*1000/8192) for k in (x,y,z))) for t,x,y,z in list(csv.reader(f))[1:]]
   values=[r[0] for r in run(rows)];print(name,y,*values,sep=',')
   if name.startswith('100') or name.startswith('HughB-walk'):
    for i,v in enumerate(values):errs[i].append(abs(v-y)/y)
   if name.startswith('HughB-nosteps') or 'static' in name or 'stationary' in name or name=='HughB-work-0.csv':assert values==[0,0]
  print('walking trace MAPE, 14 traces (community labels, not independent clinical study)',*[round(100*sum(e)/len(e),2) for e in errs]);assert sum(errs[1])<sum(errs[0])
 if args.office:
  with args.office.open() as f:rows=[(int(r['ms']),*(int(int(r[k])*1000/8192) for k in ('ax','ay','az'))) for r in csv.DictReader(f)]
  assert run(rows,784)==[(0,0),(0,0)];print('private zero-step office control: both full and all 784 start offsets zero (no raw data emitted)')
 print('PASS actual StepEstimator and optional external profile tests')
