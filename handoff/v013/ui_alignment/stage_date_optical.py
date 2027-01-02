"""Stockface date-only optical refinement, preserving the licensed pixel family."""
from pathlib import Path
import re

GLYPH_START='static const Glyph kGridDateGlyphs[] = {'
PIXEL_START='static const uint8_t kGridDatePixels[] = {'

def parse_table(raw):
    begin=raw.index(GLYPH_START)+len(GLYPH_START)
    gend=raw.index('};',begin)
    pbegin=raw.index(PIXEL_START,gend)+len(PIXEL_START)
    pend=raw.index('};',pbegin)
    glyphs=[tuple(map(int,re.findall(r'-?\d+',r))) for r in re.findall(r'\{[^}]+\}',raw[begin:gend])]
    pixels=bytes(int(x,0) for x in re.findall(r'0[xX][0-9a-fA-F]+|\b\d+\b',raw[pbegin:pend]))
    return (begin,gend,pbegin,pend),glyphs,pixels

def refine(raw):
    (begin,gend,pbegin,pend),glyphs,pixels=parse_table(raw)
    expected=set(range(48,58))|{ord('六')}
    revised=[];new_pixels=bytearray();seen=set();old_end=0
    for cp,off,w,h,adv,left,top in glyphs:
        stride=(w+7)//8
        assert off==old_end and off+stride*h<=len(pixels)
        old_end=off+stride*h
        rows=[pixels[off+i*stride:off+(i+1)*stride] for i in range(h)]
        if cp in expected:
            seen.add(cp)
            same=[i for i in range(1,h-2) if rows[i]==rows[i+1]]
            assert same, f'No interior repeated row: U+{cp:X}'
            if cp!=ord('六'):
                assert h==13 and top==-13 and adv==8
                i=min(same,key=lambda n:(abs(n-(h-2)/2),n))
                rows.insert(i+1,rows[i])
                if cp==ord('1'):
                    assert w==3 and left==1
                    left=3 # optical centering in unchanged tabular 8px advance
            else:
                assert h==15 and top==-15
                blank=[i for i in same if not any(rows[i])]
                assert blank, 'Expected a repeated internal blank row'
                del rows[min(blank,key=lambda n:(abs(n-(h-2)/2),n))]
            h=14;top=-14
        revised.append((cp,len(new_pixels),w,h,adv,left,top))
        new_pixels.extend(b''.join(rows))
    assert old_end==len(pixels) and seen==expected
    gs='\n'+''.join('    {'+','.join(map(str,g))+'},\n' for g in revised)
    ps='\n'+''.join('    '+','.join(f'0x{x:02x}' for x in new_pixels[i:i+24])+',\n' for i in range(0,len(new_pixels),24))
    return raw[:begin]+gs+raw[gend:pbegin]+ps+raw[pend:]

def install(dep):
    zh=Path(dep)/'ui/mite_theme_zh'
    p=zh/'grid_glyphs.inc';raw=p.read_text(encoding='utf8');p.write_text(refine(raw),encoding='utf8')
    def edit(path,a,b):
        s=path.read_text(encoding='utf8');assert s.count(a)==1,f'Date optical anchor {path}: {a}'
        path.write_text(s.replace(a,b,1),encoding='utf8')
    edit(zh/'zh_text.hpp','void left(const char*,int x,int baseline,Size size=Size::Small,int right=192)noexcept;',
         'void leftDateInk(const char*,int inkLeft,int baseline,int right)noexcept;\nvoid left(const char*,int x,int baseline,Size size=Size::Small,int right=192)noexcept;')
    edit(zh/'zh_text.cpp','void left(const char*p,int x,int y,Size s,int edge)noexcept{if(p)text(p,std::strlen(p),x,y,s,edge);}',
         '''// Align actual leftmost date ink rather than the tabular digit cell.
void leftDateInk(const char*p,int inkLeft,int y,int edge)noexcept{
 if(!p)return;const auto n=std::strlen(p);const auto e=inkExtent(p,n,Size::Date);
 if(e.r<e.l)return;
 const int x=inkLeft-e.l;if(x<0||x+width(p,n,Size::Date)>edge){++stats.clipped;return;}
 text(p,n,x,y,Size::Date,edge);
}
void left(const char*p,int x,int y,Size s,int edge)noexcept{if(p)text(p,std::strlen(p),x,y,s,edge);}''')
    home=Path(dep)/'ui/mite_theme_stockface/home.cpp'
    edit(home,'left(b,11,91,Size::Date,96);','leftDateInk(b,12,91,96);')
    edit(home,'left(b,11,115,Size::Date,97);','leftDateInk(b,12,115,97);')
