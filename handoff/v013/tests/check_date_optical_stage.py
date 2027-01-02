"""Verify the generated date-only optical glyph metrics, pixel extents, and all date strings."""
from pathlib import Path
from datetime import date,timedelta
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from ui_alignment.stage_date_optical import parse_table

def ink_points(g,pixels,x=0,y=0):
    cp,off,w,h,adv,left,top=g;stride=(w+7)//8
    return {(x+left+j,y+top+i) for i in range(h) for j in range(w)
            if pixels[off+i*stride+j//8]&(128>>(j%8))}

def layout(text,gs,pixels,edge):
    pts=set();x=0
    for c in text:
        g=gs[ord(c)];pts.update(ink_points(g,pixels,x));x+=g[4]
    assert pts
    shift=12-min(p[0] for p in pts)
    assert shift>=0 and x+shift<=edge
    pts={(x+shift,y) for x,y in pts}
    assert min(x for x,y in pts)==12
    return pts

def main(stage):
    p=stage/'dep_src/ui/mite_theme_zh/grid_glyphs.inc'
    _,glyphs,pixels=parse_table(p.read_text(encoding='utf8'));gs={g[0]:g for g in glyphs}
    for c in '0123456789月日周六':
        g=gs[ord(c)];pts=ink_points(g,pixels)
        assert min(y for x,y in pts)==-14 and max(y for x,y in pts)==-1
    assert gs[ord('1')][5]==3 and all(gs[ord(c)][4]==8 for c in '0123456789')
    days='一二三四五六日'
    for i in range(366):
        d=date(2028,1,1)+timedelta(days=i)
        for text,edge in [(f'{d.month}月{d.day}日',96),(f'{d.year} 周{days[d.weekday()]}',97)]:
            pts=layout(text,gs,pixels,edge)
            assert min(y for x,y in pts)==-14 and max(y for x,y in pts)==-1
    home=(stage/'dep_src/ui/mite_theme_stockface/home.cpp').read_text(encoding='utf8')
    assert home.count('leftDateInk(b,12,')==2
    assert 'if(watch_round::enabled())watch_round::date' in home
    print('PASS Date optical 14px cap band and fixed left ink, every day of leap year, unchanged round/other UI selection')
if __name__=='__main__':main(Path(sys.argv[1]))
