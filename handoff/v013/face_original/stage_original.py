"""Install the SQFMI-inspired optional third face after current UI stages."""
from pathlib import Path
import shutil

def install(src):
    src=Path(src)
    dst=src/'ui/mite_theme_stockface'
    for n in ('watch_original.hpp','original_charge.inc','original_draw.inc','SQFMI-MIT.txt','DSEG-OFL.txt'):
        shutil.copyfile(Path(__file__).with_name(n),dst/n)
    def edit(rel,a,b):
        p=src/rel;s=p.read_text(encoding='utf8')
        if s.count(a)!=1:raise SystemExit('original face drift: '+rel+' '+a[:80])
        p.write_text(s.replace(a,b),encoding='utf8')
    edit('ui/mite_theme_stockface/home.cpp','#include "watch_round.hpp"','#include "watch_round.hpp"\n#include "watch_original.hpp"')
    edit('ui/mite_theme_stockface/home.cpp','\n}\nbool drawHome(', '\n#include "original_draw.inc"\n}\nbool drawHome(')
    edit('ui/mite_theme_stockface/home.cpp',' const bool known=setTime(s.nowEpochSeconds,o.utcOffsetSeconds);',' const bool known=setTime(s.nowEpochSeconds,o.utcOffsetSeconds);\n if(watch_original::enabled()){originalFace(s,p,obs,known);return known;}')
    edit('ui/mite_theme_zh/adapter.cpp','#include "../mite_theme_stockface/home.hpp"','#include "../mite_theme_stockface/home.hpp"\n#include "../mite_theme_stockface/watch_original.hpp"')
    # Invert the completed canonical frame only for a truly displayed Home.
    # Other projections (active audio/health / safety) remain white and existing.
    edit('ui/mite_theme_zh/adapter.cpp','if(page!=mite::Page::Home)corners(h,stock,false);const auto z=textStats();','if(page!=mite::Page::Home)corners(h,stock,false);\n if(page==mite::Page::Home&&watch_original::enabled())for(auto& v:f.data)v=uint8_t(~v);\n const auto z=textStats();')

def patch_entry(path):
    path=Path(path);s=path.read_text(encoding='utf8')
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('original face entry drift: '+a[:80])
        s=s.replace(a,b)
    edit('#include "sleep_runtime.hpp"','#include "sleep_runtime.hpp"\n#include "ui/mite_theme_stockface/watch_original.hpp"')
    edit('watch_round::enabled()!=prefs.round||grayEnabled!=nextGray','watch_round::enabled()!=prefs.round||watch_original::enabled()!=prefs.original||grayEnabled!=nextGray')
    edit('  watch_round::enabled()=prefs.round;','  watch_round::enabled()=prefs.round;\n  watch_original::enabled()=prefs.original;')
    edit('prefs.round?"D":"stock"','prefs.round?"D":prefs.original?"original":"stock"')
    edit('case I::FaceToggle:prefs.round=!prefs.round;','case I::FaceToggle:prefs.cycleFace();')
    edit('else if(!strcmp(b,"FACE STOCK")||!strcmp(b,"FACE D"))','else if(!strcmp(b,"FACE STOCK")||!strcmp(b,"FACE D")||!strcmp(b,"FACE ORIGINAL"))')
    edit('prefs.round=!strcmp(b,"FACE D");','prefs.selectFace(!strcmp(b,"FACE D"),!strcmp(b,"FACE ORIGINAL"));')
    edit('if(prefs.gray)prefs.round=true;','if(prefs.gray)prefs.selectFace(true,false);')
    path.write_text(s,encoding='utf8')
