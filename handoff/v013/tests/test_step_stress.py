#!/usr/bin/env python3
"""Deterministic synthetic gait test using actual C detector; no personal traces."""
from pathlib import Path
import math,random,subprocess,tempfile
ROOT=Path(__file__).resolve().parent.parent
CASES=[('walk30',30,.55,.75,.08),('irreg30',30,.57,.55,.16),('weak30',30,.58,.25,.08),('slow30',30,.85,.5,.14),('fast30',30,.41,.65,.08),('short4',4,.57,.8,.05),('short6',6,.58,.8,.05),('short8',8,.58,.8,.1),('short12',12,.54,.6,.1)]
def gait(n,period,weak,jitter):
 rng=random.Random(1234);at=1.;peaks=[]
 for i in range(n):
  p=period*(1+rng.uniform(-jitter,jitter));amp=.27*(1+rng.uniform(-.2,.2))*(weak if i%2 else 1.0);peaks.append((at,amp,p));at+=p
 vals=[]
 for j in range(int((at+2)/.04)):
  t=j*.04;v=1+rng.uniform(-.008,.008)
  for q,a,p in peaks:v+=a*math.exp(-((t-q)/(.13*p/.55))**2)-.4*a*math.exp(-((t-q-.22*p/.55)/(.15*p/.55))**2)
  vals.append((j*40,v))
 return vals
def office():
 rng=random.Random(2);peaks=[(rng.uniform(1,58),rng.uniform(.03,.4),rng.uniform(.1,.4)) for _ in range(42)];vals=[]
 for j in range(1500):
  t=j*.04;v=1+rng.uniform(-.012,.012)+sum(a*math.exp(-((t-q)/w)**2) for q,a,w in peaks);vals.append((j*40,v))
 return vals
RUN='''#include "aos_step_detect.h"\n#include <stdio.h>\nint main(void){unsigned t;float m;unsigned steps=0;aos_step_detect_t d;aos_step_detect_init(&d);while(scanf("%u %f",&t,&m)==2)steps+=(unsigned)aos_step_detect_feed(&d,t,m);printf("%u\\n",steps);}\n'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'runner.c').write_text(RUN);exe=p/'run'
 subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'steps'),str(p/'runner.c'),str(ROOT/'steps/aos_step_detect.c'),'-lm','-o',str(exe)],check=True)
 def run(data):return int(subprocess.check_output([str(exe)],input=''.join(f'{t} {v:.6f}\n' for t,v in data).encode()))
 expected={'walk30':31,'irreg30':30,'weak30':26,'slow30':23,'fast30':31,'short4':0,'short6':0,'short8':9,'short12':13}
 for name,*params in CASES:
  value=run(gait(*params));print(name,value);assert value==expected[name],(name,value)
 assert run(office())==0;assert run([(j*40,1.0) for j in range(1500)])==0
 # Dropping every fifth reading tests routine 80ms gaps. Larger interruption
 # breaks history and cannot create credits by interpolation across the gap.
 data=gait(30,.55,.75,.08);one=run([r for i,r in enumerate(data) if i%5!=4]);long=run([r for r in data if not 7000<=r[0]<7320]);print('DROP every5th',one,'GAP 320ms',long)
 assert one==31 and long==30
 assert run([r for i,r in enumerate(office()) if i%5!=4])==0
 print('PASS deterministic synthetic gait/short-walk/office/static/dropped-frame checks; weak/short and one-step overcount limitations remain')
