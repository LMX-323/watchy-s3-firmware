"""Overlay the frozen v0.13 home renderer only after baseline verification."""
from hashlib import sha256
from pathlib import Path
import shutil


def install(dest, integrated=False):
    home = dest / 'home.cpp'
    data = home.read_bytes()
    if sha256(data).hexdigest() != '30274812283d2b5116fdca863be2f27b4735795ade8965bd6d646b8286746368':
        raise SystemExit('Face D expects the pinned v0.13 home.cpp')
    text = data.decode('utf-8')
    start = text.index(' if(known)stock.drawTime();')
    end = text.index('\n', start)
    text = text[:start] + (' if(known){if(watch_round::enabled())watch_round::clock(MiteOS::currentTime);else stock.drawTime();}' if integrated else ' if(known)watch_round::clock(MiteOS::currentTime);') + text[end:]
    start = text.index(' char b[24]{};\n if(known){')
    end = text.index('}else left("日期未同步"', start)
    text = text[:start] + (' if(known){\n  if(watch_round::enabled())watch_round::date(MiteOS::currentTime);else {char b[24]{};'+text[start:end].split('if(known){',1)[1]+'}\n ' if integrated else ' if(known){\n  watch_round::date(MiteOS::currentTime);\n ') + text[end:]
    text = text.replace('left("模拟",94,107,sm,124)', 'left("模拟",watch_round::enabled()?99:94,107,sm,124)' if integrated else 'left("模拟",99,107,sm,124)')
    text = text.replace('center("?",170,90,sm,17);', 'if(watch_round::enabled())watch_round::put(watch_round::unknown[0],170,90);else center("?",170,90,sm,17);' if integrated else 'watch_round::put(watch_round::unknown[0],170,90);')
    text = text.replace('  degreeC(188-unitW,top,unitW,unitH);', '''  if(watch_round::enabled() && unitW>=20 && unitH>=14){
   watch_round::put(watch_round::units[0],171,top+14);
   watch_round::put(watch_round::units[1],182,top+14);
  }else degreeC(188-unitW,top,unitW,unitH);''')
    for name in ('watch_round.hpp', 'coverage.hpp', 'glyphs.inc', 'Nunito-OFL.txt', 'Sarasa-OFL.txt'):
        shutil.copyfile(Path(__file__).with_name(name), dest/name)
    home.write_bytes(('#include "watch_round.hpp"\n' + text).encode('utf-8'))
