"""Install the localized Watchy example face collection after current UI stages."""
from pathlib import Path
import shutil

def install(src):
    src=Path(src)
    dst=src/'ui/mite_theme_stockface'
    for n in ('watch_original.hpp','original_charge.inc','original_draw.inc','SQFMI-MIT.txt','DSEG-OFL.txt','merchant_basic_dos_mac.inc','merchant_mac_art.inc','merchant_games.inc','merchant_starry_light.inc','merchant_starry_assets.inc','NotoSerif-OFL.txt','StarryHorizon-MIT.txt'):
        shutil.copyfile(Path(__file__).with_name(n),dst/n)
    def edit(rel,a,b):
        p=src/rel;s=p.read_text(encoding='utf8')
        if s.count(a)!=1:raise SystemExit('original face drift: '+rel+' '+a[:80])
        p.write_text(s.replace(a,b),encoding='utf8')
    edit('ui/mite_theme_stockface/home.cpp','#include "watch_round.hpp"','#include "watch_round.hpp"\n#include "watch_original.hpp"')
    edit('ui/mite_theme_stockface/home.cpp','\n}\nbool drawHome(', '\n#include "original_draw.inc"\n#include "merchant_basic_dos_mac.inc"\n#include "merchant_games.inc"\n#include "merchant_starry_light.inc"\n}\nbool drawHome(')
    edit('ui/mite_theme_stockface/home.cpp',' const bool known=setTime(s.nowEpochSeconds,o.utcOffsetSeconds);',' const bool known=setTime(s.nowEpochSeconds,o.utcOffsetSeconds);\n if(watch_original::enabled()){originalFace(s,p,obs,known);return known;}\n switch(watch_original::merchant()){case 1:merchantBasic(s,p,obs,known);return known;case 2:merchantDos(s,p,obs,known);return known;case 3:merchantMacPaint(s,p,obs,known);return known;case 4:merchantPokemon(s,p,obs,known);return known;case 5:merchantMario(s,p,obs,known);return known;case 6:merchantTetris(s,p,obs,known);return known;case 7:merchantStarry(s,p,obs,known);return known;case 8:merchantLight(s,p,obs,known);return known;default:break;}')
    edit('ui/mite_theme_zh/adapter.cpp','#include "../mite_theme_stockface/home.hpp"','#include "../mite_theme_stockface/home.hpp"\n#include "../mite_theme_stockface/watch_original.hpp"')
    # Invert the completed canonical frame only for a truly displayed Home.
    # Other projections (active audio/health / safety) remain white and existing.
    edit('ui/mite_theme_zh/adapter.cpp','if(page!=mite::Page::Home)corners(h,stock,false);const auto z=textStats();','if(page!=mite::Page::Home)corners(h,stock,false);\n if(page==mite::Page::Home&&watch_original::inverted())for(auto& v:f.data)v=uint8_t(~v);\n const auto z=textStats();')

def patch_entry(path):
    path=Path(path);s=path.read_text(encoding='utf8')
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('original face entry drift: '+a[:80])
        s=s.replace(a,b)
    edit('#include "sleep_runtime.hpp"','#include "sleep_runtime.hpp"\n#include "ui/mite_theme_stockface/watch_original.hpp"')
    edit('watch_round::enabled()!=prefs.round||grayEnabled!=nextGray','watch_round::enabled()!=prefs.round||watch_original::enabled()!=prefs.original||watch_original::merchant()!=prefs.merchant||grayEnabled!=nextGray')
    edit('  watch_round::enabled()=prefs.round;','  watch_round::enabled()=prefs.round;\n  watch_original::enabled()=prefs.original;\n  watch_original::merchant()=prefs.merchant;')
    edit('prefs.round?"D":"stock"','prefs.faceId()')
    edit('case I::FaceToggle:prefs.round=!prefs.round;','case I::FaceToggle:prefs.cycleFace();')
    edit('else if(!strcmp(b,"FACE STOCK")||!strcmp(b,"FACE D"))','else if(!strcmp(b,"FACE STOCK")||!strcmp(b,"FACE D")||!strcmp(b,"FACE ORIGINAL")||merchantFaceCommand(b))')
    edit('prefs.round=!strcmp(b,"FACE D");','if(auto m=merchantFaceCommand(b))prefs.selectMerchant(m);else prefs.selectFace(!strcmp(b,"FACE D"),!strcmp(b,"FACE ORIGINAL"));')
    edit('if(prefs.gray)prefs.round=true;','if(prefs.gray)prefs.selectFace(true,false);')
    path.write_text(s,encoding='utf8')
