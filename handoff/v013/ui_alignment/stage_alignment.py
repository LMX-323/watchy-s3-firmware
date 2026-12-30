"""Visual alignment overlay; pinned glyph data and original functional code unchanged."""
from hashlib import sha256
from pathlib import Path

def edit(path, digest, substitutions):
    raw = path.read_bytes()
    if sha256(raw).hexdigest()!=digest:
        raise SystemExit(f"Visual alignment expects integrated v0.13 input: {path}")
    text=raw.decode()
    for old,new in substitutions:
        if text.count(old)!=1:
            raise SystemExit(f"Visual alignment expected one anchor in {path}: {old[:80]}")
        text=text.replace(old,new)
    path.write_bytes(text.encode())

def install(src: Path):
    zh=src/'ui/mite_theme_zh'
    edit(zh/'zh_text.cpp','e81a77c2db248ad18c0ea61c2ce5a3534909efd1d31f26a16fd235c08f00154a',[
      ('void glyph(const GlyphRef&r,int x,int y){', '''// In compact mixed-script labels, 8px Latin caps are optically low
// against the 12px CJK design. Move the Latin run together, not each glyph.
// Preserve pure Latin, Date, Numeric and natural lower-case descenders.
bool cjkRow(const char*p,size_t n,Size s){
 if(s==Size::Date||s==Size::Numeric)return false;
 for(size_t i=0;i<n;){const auto cp=rune(reinterpret_cast<const uint8_t*>(p),n,i);
  if((cp>=0x3400&&cp<=0x9fff)||(cp>=0xf900&&cp<=0xfaff))return true;}
 return false;
}
int opticalY(uint32_t cp,Size s,bool mixed){
 if(!mixed)return 0;
 return ((cp>=33&&cp<=126)||cp==0xb7)?(s==Size::Heading?-4:-2):0;
}
struct InkX {int l=10000,r=-10000;};
InkX inkExtent(const char*p,size_t n,Size s){
 InkX e;int x=0;for(size_t i=0;i<n;){const auto cp=safe(rune(reinterpret_cast<const uint8_t*>(p),n,i));
  if(!cp)continue;auto z=item(s,cp,false,false);if(!z.g)continue;const auto&g=*z.g;
  if(g.width){const int l=x+g.left,r=l+g.width-1;if(l<e.l)e.l=l;if(r>e.r)e.r=r;}
  x+=g.advance;
 }return e;
}
void glyph(const GlyphRef&r,int x,int y){'''),
      ('void text(const char*p,size_t n,int x,int y,Size s,int right){\n for', 'void text(const char*p,size_t n,int x,int y,Size s,int right){\n const bool mixed=cjkRow(p,n,s);\n for'),
      ('glyph(ref,x,y);x+=ref.g->advance;}\n}\n}\nvoid resetTextStats', 'glyph(ref,x,y+opticalY(cp,s,mixed));x+=ref.g->advance;}\n}\n}\nvoid resetTextStats'),
      ('void left(const char*p,int x,int y,Size s,int edge)', '''void centerInk(const char*p,int x,int y,Size s,int box)noexcept{
 if(!p)return;const auto n=std::strlen(p);const int w=width(p,n,s);
 const auto ink=inkExtent(p,n,s);if(ink.r<ink.l){center(p,x,y,s,box);return;}
 const int shifted=x-(ink.l+ink.r)/2,lo=x-box/2,hi=x+(box+1)/2;
 // Grid/title labels occupy the same visual row as adjacent CJK labels,
 // even when an individual label is entirely Latin (e.g. Codex).
 int labelY=y;
 if(s!=Size::Date&&s!=Size::Numeric&&!cjkRow(p,n,s))labelY+=(s==Size::Heading?-4:-2);
 // Preserve normal box guarantees, especially for dynamic numbers.
 if(shifted<lo||shifted+w>hi){center(p,x,labelY,s,box);return;}
 text(p,n,shifted,labelY,s,hi);
}
void left(const char*p,int x,int y,Size s,int edge)'''),
      ('const auto start=x;unsigned row=0;const auto s=Size::Small;', 'const auto start=x;unsigned row=0;const auto s=Size::Small;\n const bool mixed=cjkRow(p,n,s);'),
      ('glyph(ref,x,y);x+=ref.g->advance;}\n}\n}}','glyph(ref,x,y+opticalY(cp,s,mixed));x+=ref.g->advance;}\n}\n}}')
    ])
    edit(zh/'zh_text.hpp','96606d68c1ac8e5d6058dbb38ba3930db45e18178f8f88f89ea26d5e6a3a496d',[
      ('void center(const char*,int x,int baseline,Size size=Size::Small,int width=184)noexcept;', '''void center(const char*,int x,int baseline,Size size=Size::Small,int width=184)noexcept;
// Optical horizontal centering for fixed UI labels; numeric cells remain tabular.
void centerInk(const char*,int x,int baseline,Size size=Size::Small,int width=184)noexcept;''')
    ])
    edit(zh/'adapter.cpp','743bcef2b843c083f4a83257b16024fb9902a93e7c5ad14f7f703d216c5ac556',[
      ('void corners(const mite2::Hints&h,bool stock,bool face){','''void drawCenteredIcon(const uint8_t* bits,int x,int y){
 int l=20,t=20,r=-1,b=-1;
 for(int row=0;row<20;++row)for(int col=0;col<20;++col)
  if(pgm_read_byte(bits+row*3+col/8)&(0x80>>(col%8))){
   if(col<l)l=col;if(col>r)r=col;if(row<t)t=row;if(row>b)b=row;
  }
 if(r<l||b<t)return;
 // Center actual black pixels within the unchanged 20x20 button slot.
 mDisplay.drawBitmap(x+(19-l-r)/2,y+(19-t-b)/2,bits,20,20,FOREGROUND_COLOR);
}
void corners(const mite2::Hints&h,bool stock,bool face){'''),
      ('::Page::drawButtonIcon(k.stock,bits);\n   if(r)right(label(a),173,b?190:20,sm,130);else left(label(a),27,b?190:20,sm,99);',
       'drawCenteredIcon(bits,k.x,k.y);\n   if(r)right(label(a),173,b?191:21,sm,130);else left(label(a),27,b?191:21,sm,99);'),
      ('void title(const char*s){center(s,100,43,body);}','void title(const char*s){centerInk(s,100,43,body);}')
    ])
    edit(src/'mite_dep/src/UI/AppPage.cpp','f39e943514d08aa8880023f391e1111dc1723570b261bc4a3bdc03899bc280b0',[
      ('watchy::mite_zh::center(pageTitles','watchy::mite_zh::centerInk(pageTitles'),
      ('drawCentreString(String(currentAppPage + 1) + " / " + String(APP_PAGE_COUNT), 100, 15, false);',
       'drawCentreString(String(currentAppPage + 1) + " / " + String(APP_PAGE_COUNT), 100, 21, false);')
    ])
