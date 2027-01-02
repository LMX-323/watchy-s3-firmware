"""Derive compact, disjoint reader glyphs from the exact approved pixel font.
Reuse base firmware kGridSmall; pack only extra ZLabs glyphs and missing Noto
glyphs. The previous immutable ebook_font.inc is an input, never linked whole.
"""
from pathlib import Path
import argparse, hashlib, importlib.util, re, sys, unicodedata
from fontTools.ttLib import TTFont
PIN='c4bf6069b8e5e31dc42c81f310afbc322c2cbc843ceba6c871358f9f1aaae033'
def load_native(base):
 p=base/'ui/mite_theme_pixel/make_native_glyphs.py'
 spec=importlib.util.spec_from_file_location('watchy_native',p)
 mod=importlib.util.module_from_spec(spec);sys.modules[spec.name]=mod;spec.loader.exec_module(mod);return mod
def shared_set(base):
 s=(base/'ui/mite_theme_pixel/grid_glyphs.inc').read_text(encoding='utf8')
 s=s.split('static const uint8_t kGridSmallPixels')[0]
 return {int(c) for c in re.findall(r'^\s*\{(\d+),',s,re.M)}
def pack(g):
 cw=8 if g.cp<128 else 16
 x=int((cw-g.advance)/2)+g.left;y=14+g.top
 if g.w and (x<0 or x+g.w>cw or y<0 or y+g.h>16):return None
 rows=[0]*16
 for i,r in enumerate(g.rows):
  rows[y+i]=r<<(16-x-g.w)
 return b''.join(v.to_bytes(2,'big') for v in rows)
def read_noto(p):
 s=p.read_text(encoding='utf8');assert 'a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da' in s
 data=bytes(int(a,16) for a in re.findall(r'0x([0-9a-fA-F]{2})',s.split('};',1)[0]))
 m={}
 for lo,hi,offset,start in re.findall(r'if\(cp>=(\d+)u&&cp<=(\d+)u\)return glyphBits\+32u\*\((\d+)u\+cp-(\d+)u\);',s):
  lo,hi,offset,start=map(int,(lo,hi,offset,start))
  assert lo==start
  for cp in range(lo,hi+1):
   k=32*(offset+cp-start);m[cp]=data[k:k+32];assert len(m[cp])==32
 assert m and 0xfffd in m
 return m
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--base',required=True,type=Path);p.add_argument('--zlabs',required=True,type=Path);p.add_argument('--previous-noto',required=True,type=Path);p.add_argument('--out',required=True,type=Path);p.add_argument('--book',type=Path);a=p.parse_args()
 assert hashlib.sha256(a.zlabs.read_bytes()).hexdigest()==PIN
 shared=shared_set(a.base)
 mod=load_native(a.base)
 source={cp for cp in TTFont(a.zlabs).getBestCmap() if cp>=32 and unicodedata.category(chr(cp))[0] not in ("C","M")};raw,info=mod.tt_native(a.zlabs,12,source);norm,base=mod.normalize(raw,12)
 supplement={cp:pack(g) for cp,g in norm.items() if cp not in shared and cp>=32}
 skipped={cp for cp,b in supplement.items() if b is None};supplement={cp:b for cp,b in supplement.items() if b is not None}
 noto=read_noto(a.previous_noto);replacement=noto[0xfffd]
 # Skip known tofu and empty glyphs; missing characters use one deterministic replacement.
 fallback={cp:b for cp,b in noto.items() if cp not in shared and cp not in supplement and cp!=0xfffd and b!=replacement and any(b)}
 assert not shared.intersection(supplement) and not shared.intersection(fallback) and not supplement.keys()&fallback.keys()
 lines=['// Watchy Reader Pixel Extension, SIL OFL 1.1, see FONT_LICENSE.txt',
        '// Z Labs Pixel 12px M CN, Build_20260519 SHA256 '+PIN,
        '// Native 12px source geometry centred in unchanged 16px reading cells.',
        '// Shared firmware glyphs are omitted; nonoverlapping Noto glyphs only.',
        '#pragma once','#include <stdint.h>','#include <stddef.h>','namespace watchy_ebook {']
 def emit(name,items,typ):
  codes=sorted(items)
  lines.append('static const '+typ+' '+name+'Codes[]={')
  lines.extend(','.join(str(x) for x in codes[i:i+16])+',' for i in range(0,len(codes),16))
  lines.append('};');lines.append('static const uint8_t '+name+'Bits[]={')
  lines.extend(','.join('0x%02x'%v for v in items[cp])+',' for cp in codes)
  lines.append('};')
 emit('pixel',supplement,'uint32_t')
 emit('rare',fallback,'uint16_t')
 lines.append('static const uint8_t replacementGlyph[32]={'+','.join('0x%02x'%v for v in replacement)+'};')
 lines += [
 'template<class T,size_t N> inline const uint8_t* findGlyph(const T(&codes)[N],const uint8_t* bits,uint32_t cp){',
 ' size_t lo=0,hi=N;while(lo<hi){size_t mid=(lo+hi)/2;if(codes[mid]<cp)lo=mid+1;else hi=mid;}',
 ' return lo<N&&codes[lo]==cp?bits+32u*lo:nullptr;',
 '}',
 'inline const uint8_t* pixelGlyph(uint32_t cp){return findGlyph(pixelCodes,pixelBits,cp);}',
 'inline const uint8_t* rareGlyph(uint32_t cp){return findGlyph(rareCodes,rareBits,cp);}',
 'inline const uint8_t* glyph(uint32_t cp){if(auto p=pixelGlyph(cp))return p;if(auto p=rareGlyph(cp))return p;if(auto p=pixelGlyph(0xfffd))return p;return replacementGlyph;}',
 '}']
 a.out.write_text('\n'.join(lines)+'\n',encoding='ascii')
 print(info,base)
 print('shared',len(shared),'pixel supplements',len(supplement),'rare fallback (only disjoint)',len(fallback),'source rejected outside cell',len(skipped))
 print('packed bytes',len(supplement)*36+len(fallback)*34+32)
 if a.book:
  book=a.book.read_text(encoding='utf-8-sig')
  counts=[0,0,0,0]
  missing=set()
  for c in book:
   cp=ord(c)
   if c in '\r\n\t' or cp==0xfeff:continue
   if cp in shared:counts[0]+=1
   elif cp in supplement:counts[1]+=1
   elif cp in fallback:counts[2]+=1
   else:counts[3]+=1;missing.add(cp)
  print('book occurrences shared/pixel-new/rare-fallback/replacement',counts,'missing',list(map(hex,sorted(missing))))
  assert not missing
if __name__=='__main__':main()
