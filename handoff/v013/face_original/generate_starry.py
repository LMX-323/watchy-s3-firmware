from pathlib import Path
import hashlib,math,re,struct,zipfile,sys
from PIL import Image,ImageDraw,ImageFont

ROOT=Path(__file__).resolve().parent
fontpath=Path(sys.argv[2])
font=ImageFont.truetype(str(fontpath),66)
font.set_variation_by_axes([650])
chars='0123456789:-'
with zipfile.ZipFile(sys.argv[1]) as z:
    stars=z.read('Watchy/examples/WatchFaces/StarryHorizon/stars.h').decode('utf8')
points=[tuple(map(int,m)) for m in re.findall(r'\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(\d+)\s*\}',stars)]
assert len(points)==900 and all(-30<=x<=229 and -30<=y<=229 and 0<=r<=2 for x,y,r in points)
print('Original stars:', len(points),hashlib.sha256(stars.encode()).hexdigest())
lines=['// Generated bitmap subset from Noto Serif SC 2.02; SIL OFL 1.1, see NotoSerif-OFL.txt.', '// Original static star field from Dan Delany 2021, MIT; see StarryHorizon-MIT.txt.', 'struct MerchantStarGlyph { uint16_t offset; uint8_t w,h; int8_t left,top; uint8_t advance; };']
allbits=[];records=[]
for ch in chars:
    x,y,r,b=font.getbbox(ch,anchor='ls')
    im=Image.new('L',(r-x,b-y)); ImageDraw.Draw(im).text((-x,-y),ch,font=font,fill=255,anchor='ls')
    # Match high-contrast original font without aliasing or greys. Bitmap is packed MSB-first.
    bits=[int(v>=128) for v in im.getdata()]; bits.extend([0]*(-len(bits)%8))
    records.append((len(allbits),r-x,b-y,x,y,int(round(font.getlength(ch)))))
    allbits.extend(sum(bits[i+j]<<(7-j) for j in range(8)) for i in range(0,len(bits),8))
assert len(allbits)<65536
lines += ['static const MerchantStarGlyph merchantStarGlyphs[] = {']+['    {'+','.join(map(str,v))+'}, // '+ch for ch,v in zip(chars,records)]+['};']
lines += ['static const uint8_t merchantStarPixels[] = {']+['    '+','.join(f'0x{b:02x}' for b in allbits[i:i+24])+',' for i in range(0,len(allbits),24)]+['};']
lines += ['struct MerchantStarPoint { int16_t x,y; uint8_t r; };','static const MerchantStarPoint merchantStars[] = {']+['    {'+','.join(map(str,p))+'},' for p in points]+['};']
lines += ['static const int16_t merchantSin[] = {', '    '+','.join(str(round(32767*math.sin(math.tau*i/60))) for i in range(60)), '};']
text='\n'.join(lines)+'\n';(ROOT/'merchant_starry_assets.inc').write_text(text,encoding='utf8')
print('Glyphs',records,'bytes',len(allbits),'font sha256',hashlib.sha256(fontpath.read_bytes()).hexdigest())
