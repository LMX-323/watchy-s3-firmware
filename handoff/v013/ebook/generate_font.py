"""Create original 1bpp 16px e-paper glyphs from licensed Noto Sans SC.
Input from https://github.com/google/fonts/tree/main/ofl/notosanssc.
"""
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import sys,hashlib
font=Path(sys.argv[1]); out=Path(sys.argv[2])
f=ImageFont.truetype(str(font),15);f.set_variation_by_axes([450])
latin=ImageFont.truetype(str(font),12);latin.set_variation_by_axes([450])
ranges=[(32,126),(0x3000,0x303f),(0x3400,0x4dbf),(0x4e00,0x9fff),(0xff00,0xffef),(0x2000,0x206f),(0x2100,0x214f),(0x2500,0x257f),(0xfe50,0xfe6f),(0xfffd,0xfffd)]
data=bytearray()
for a,z in ranges:
 for cp in range(a,z+1):
  im=Image.new('1',(16,16),0);d=ImageDraw.Draw(im)
  d.fontmode='1';c=chr(cp);w=8 if cp<128 else 16;face=latin if cp<128 else f
  box=d.textbbox((0,0),c,font=face,anchor='lt');cw=max(1,box[2]-box[0]);ch=max(1,box[3]-box[1])
  glyph=Image.new('1',(cw,ch),0);gd=ImageDraw.Draw(glyph);gd.fontmode='1';gd.text((-box[0],-box[1]),c,font=face,fill=1,anchor='lt')
  if cw>w or ch>16:glyph=glyph.resize((min(w,cw),min(ch,16)),Image.Resampling.NEAREST)
  im.paste(glyph,((w-glyph.width)//2,(16-glyph.height)//2))
  data.extend(im.tobytes())
with out.open('w',encoding='ascii') as o:
 o.write('// Watchy Reader CJK; OFL-1.1. Input SHA256 '+hashlib.sha256(font.read_bytes()).hexdigest()+'\n#pragma once\n#include <stdint.h>\nnamespace watchy_ebook {\nstatic const uint8_t glyphBits[]={\n')
 for i in range(0,len(data),32):o.write(','.join('0x%02x'%v for v in data[i:i+32])+',\n')
 o.write('};\ninline const uint8_t* glyph(uint32_t cp){\n')
 skip=0
 for a,z in ranges:
  o.write(f' if(cp>={a}u&&cp<={z}u)return glyphBits+32u*({skip}u+cp-{a}u);\n');skip+=z-a+1
 o.write(f' return glyphBits+32u*{skip-1}u;\n}}\n}}\n')
print(len(data),len(data)//32)
