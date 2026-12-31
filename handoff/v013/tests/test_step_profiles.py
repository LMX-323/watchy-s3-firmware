#!/usr/bin/env python3
"""Replay sole actual C++ prominence StepEstimator. External reference traces are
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
int main(int argc,char**argv){assert(argc==2);unsigned t;int x,y,z;std::vector<S> rows;while(scanf("%u %d %d %d",&t,&x,&y,&z)==4){assert(x>=-32768&&x<=32767&&y>=-32768&&y<=32767&&z>=-32768&&z<=32767);rows.push_back({t,(short)x,(short)y,(short)z});}const unsigned n=atoi(argv[1]);assert(n&&n<=rows.size());unsigned full=0,worst=0;for(unsigned i=0;i<n;++i){lab::StepEstimator a;unsigned c=0;for(unsigned j=i;j<rows.size();++j){auto s=rows[j];c+=a.sample(s.t,s.x,s.y,s.z);}if(!i)full=c;if(c>worst)worst=c;}printf("%u %u\n",full,worst);}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'runner.cpp').write_text(PROGRAM);exe=p/'run';obj=p/'step.o'
 subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'steps'),'-c',str(root/'steps/aos_step_detect.c'),'-o',str(obj)],check=True)
 subprocess.run(['c++','-std=c++11','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'steps'),'-I'+str(root/'Zhiyu'),str(p/'runner.cpp'),str(obj),'-lm','-o',str(exe)],check=True)
 def run(data,starts=1):
  out=subprocess.check_output([str(exe),str(starts)],input=''.join(f'{t} {x} {y} {z}\n' for t,x,y,z in data),text=True);return tuple(map(int,out.split()))
 def synthetic(n,period=.58,weak=.55):
  peaks=[(1+i*period,.27*(1 if i%2==0 else weak)) for i in range(n)];rows=[]
  for j in range(int((3+n*period)/.04)):
   t=j*.04;v=1+sum(a*math.exp(-((t-q)/(.13*period/.55))**2)-.4*a*math.exp(-((t-q-.22*period/.55)/(.15*period/.55))**2) for q,a in peaks);rows.append((j*40,0,0,round(v*1000)))
  return rows
 for n,expected in [(4,0),(6,0),(8,8),(12,12),(30,30)]:
  result=run(synthetic(n));print('synthetic 25Hz',n,result);assert result==(expected,expected)
 static=run([(i*40,0,0,1000) for i in range(1500)]);assert static==(0,0)
 for name,period,weak,expected in [('slow',.85,.5,30),('weak',.58,.25,26),('fast',.41,.65,30)]:
  result=run(synthetic(30,period,weak));print('synthetic 25Hz',name,result);assert result==(expected,expected)
 d=synthetic(30);drop=run([r for i,r in enumerate(d) if i%5!=4]);gap=run([r for r in d if not 7000<=r[0]<7320]);print('synthetic drop',drop,'gap',gap);assert drop==(30,30) and gap==(26,26)
 if args.public_dir:
  truth={**{f'100{("_"+str(i)) if i else ""}.csv':100 for i in range(8)},'HughB-walk-1834.csv':1834,'HughB-walk-2331.csv':2331,'HughB-walk-2350.csv':2350,'HughB-walk-6605.csv':6605,'HughB-walk-a3070-b3046.csv':3070,'HughB-walk-a10021-b10248.csv':10021,'HughB-drive-29min-0.csv':0,'HughB-drive-36min-0.csv':0,'HughB-drive-a3-b136.csv':3,'HughB-drive-18.csv':18,'HughB-work-0.csv':0,'HughB-work-66.csv':66,'HughB-general-a260-b573.csv':260,'HughB-housework-a958-b2658.csv':958,'HughB-mixed-390.csv':390,'MrPloppy-stationary-0.csv':0,'HughB-static-0.csv':0,'HughB-nosteps1.csv':0,'HughB-nosteps2.csv':0,'HughB-nosteps3.csv':0}
  errs=[];print('public,reference,prominence (native timestamps, 8192 counts/g converted to integer mg)')
  # Exact historical PROMINENCE results from pinned public reference traces.
  expected=[112,110,110,102,88,95,97,89,1796,2316,2229,4973,2863,8619,20,11,0,0,0,43,202,321,276,0,0,0,0,0]
  for (name,y),prior in zip(truth.items(),expected):
   with (args.public_dir/name).open() as f:
    rows=[(int(t),*(int(int(k)*1000/8192) for k in (x,y,z))) for t,x,y,z in list(csv.reader(f))[1:]]
   value=run(rows)[0];print(name,y,value,sep=',');assert value==prior,(name,value,prior)
   if name.startswith('100') or name.startswith('HughB-walk'):
    errs.append(abs(value-y)/y)
   if name.startswith('HughB-nosteps') or 'static' in name or 'stationary' in name or name=='HughB-work-0.csv':assert value==0
  print('walking trace MAPE, 14 traces (community labels, not independent clinical study)',round(100*sum(errs)/len(errs),2))
 if args.office:
  with args.office.open() as f:rows=[(int(r['ms']),*(int(int(r[k])*1000/8192) for k in ('ax','ay','az'))) for r in csv.DictReader(f)]
  assert run(rows,784)==(0,0);print('private zero-step office control: both full and all 784 start offsets zero (no raw data emitted)')
 print('PASS sole prominence StepEstimator and optional pinned public reference tests')
