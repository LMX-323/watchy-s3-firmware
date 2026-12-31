#!/usr/bin/env python3
"""Compile actual staged UI and portable policy regression; no device work.
Run AFTER stage_fault_ui.install() on the supplied stage. No input tree writes.
"""
from argparse import ArgumentParser
from pathlib import Path
import os,re,subprocess

def main():
 p=ArgumentParser(description=__doc__);p.add_argument('--stage',type=Path,required=True);p.add_argument('--host-shim',type=Path,required=True);p.add_argument('--cxx',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 stage=a.stage.resolve();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True);host=a.host_shim.resolve();cc=a.cxx.resolve();here=Path(__file__).parent
 glyph=(stage/'dep_src/ui/mite_theme_zh/grid_glyphs.inc').read_text(encoding='utf8').split('kGridSmallGlyphs[] = {')[1].split('};')[0]
 chars={chr(int(x)) for x in re.findall(r'\{(\d+),',glyph)}
 text=(here/'fault_policy.hpp').read_text(encoding='utf-8-sig')+(here/'stage_fault_ui.py').read_text(encoding='utf-8-sig')
 missing={c for c in text if '\u3400'<=c<='\u9fff'}-chars
 assert not missing,missing
 print('Diagnostic small font glyphs verified')
 os.environ['PATH']=str(cc.parent)+os.pathsep+os.environ['PATH']
 def run(*args):subprocess.run(list(map(str,args)),check=True)
 run(cc,'-std=c++17','-Wall','-Wextra','-I'+str(stage/'Zhiyu'),'-I'+str(stage/'dep_src'),here/'test_fault_policy.cpp','-o',out/'fault-policy.exe');run(out/'fault-policy.exe')
 flags=(stage/'include_flags.txt').read_text(encoding='utf8').split();assert all(Path(f[2:]).is_dir() for f in flags if f.startswith('-I'))
 flags='-std=c++11 -Os -ffunction-sections -fdata-sections -DARDUINO=100 -DARDUINO_ARCH_ESP32=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DARDUINO_USB_MODE=1 -DWATCHY_EXPANDED_DIAGNOSTIC_ONLY=1 -DWATCHY_MITE_DEPENDENCY_DIAGNOSTIC_ONLY=1 -Wno-multichar -Wno-overflow -Wno-literal-suffix -D_USE_MATH_DEFINES -finput-charset=UTF-8'.split()+['-I'+str(host)]+flags
 objs=[]
 for src in sorted((stage/'Zhiyu/src').glob('unit*.cpp')):
  obj=out/('fault-'+src.name+'.o');run(cc,*flags,'-c',src,'-o',obj);objs.append(obj)
 run(cc,*flags,stage/'dep_src/ui/paper_ui.cpp','-c','-o',out/'planner.o');objs.append(out/'planner.o')
 run(cc,*flags,here/'test_fault_render.cpp',*objs,'-Wl,--gc-sections','-o',out/'fault-render.exe');run(out/'fault-render.exe')
if __name__=='__main__':main()
