#include "ebook_core.hpp"
#include "ebook_font.inc"
#include <cassert>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
using namespace watchy_ebook;
struct Reader { std::string bytes;uint32_t fail=~0u; bool byte(uint32_t n,uint8_t&b){if(n>=bytes.size()||n==fail)return false;b=uint8_t(bytes[n]);return true;} };
unsigned paginate(Reader& r){
 uint32_t at=0,count=0;Page p{};Trail t;
 while(at<r.bytes.size()){
  assert(page(r,r.bytes.size(),at,p));assert(p.start==at&&p.next>at&&p.next<=r.bytes.size());
  for(auto& row:p.rows){unsigned end=0;for(unsigned i=0;i<row.count;++i){auto c=row.cells[i];assert(c.column>=end&&c.column+width(c.cp)<=Cols);end=c.column+width(c.cp);}}
  uint32_t next=p.next;if(next<r.bytes.size()){assert((uint8_t(r.bytes[next])&0xc0)!=0x80);t.forward(next);}
  at=next;++count;
 }
 for(unsigned i=0;i<History&&t.count;++i){auto prev=t.offset;assert(t.backward()&&t.offset<prev);assert(page(r,r.bytes.size(),t.offset,p)&&p.next==prev);}
 return count;
}
int main(int argc,char**argv){
 assert(txtName("书名.txt")&&txtName("book.TXT")&&!txtName("../bad.txt")&&!txtName("x.pdf")&&!txtName(".bad.txt"));
 Reader r;for(unsigned i=0;i<10000;++i)r.bytes+="中文故事ASCII 123！\r\n下一段。\n";r.bytes="\xef\xbb\xbf"+r.bytes;
 std::cout<<"synthetic "<<r.bytes.size()<<" bytes "<<paginate(r)<<" pages\n";
 Reader indent{"　　	  開頭\n    第二段\n未縮排\n　　\n下一段"};Page ip{};
 assert(page(indent,indent.bytes.size(),0,ip));
 assert(ip.rows[0].count&&ip.rows[0].cells[0].column==2);
 assert(ip.rows[1].count&&ip.rows[1].cells[0].column==2);
 assert(ip.rows[2].count&&ip.rows[2].cells[0].column==0);
 assert(ip.rows[3].count==0&&ip.rows[4].cells[0].column==0);
 Reader continuation{"甲乙丙　丁戊"};Page cp{};
 assert(page(continuation,continuation.bytes.size(),9,cp)&&cp.rows[0].cells[0].cp==0x3000&&cp.rows[0].cells[0].column==0);
 static_assert(Rows==11,"immersive page count");
 Reader malformed{"a\xff" "b\xe2\x82" "z\n"};Page pg;assert(page(malformed,malformed.bytes.size(),0,pg));assert(pg.rows[0].count==5&&pg.rows[0].cells[1].cp==0xfffd&&pg.rows[0].cells[3].cp==0xfffd&&pg.rows[0].cells[4].cp=='z');
 r.fail=2;assert(!page(r,r.bytes.size(),0,pg)&&pg.error);r.fail=~0u;
 Bookmark b{};b.identity=100;b.size=1000;b.seq=2;b.trail.forward(10);b.trail.forward(20);b.seal();assert(b.valid(100,1000));assert(!b.valid(101,1000));b.trail.offset=11;assert(!b.valid(100,1000));
 const auto* x=pixelGlyph(0x84cb);assert(x&&std::any_of(x,x+32,[](uint8_t v){return v!=0;}));assert(!pixelGlyph(0x4e2d));assert(rareGlyph(0xfe54));assert(glyph(0x10ffff)==glyph(0xfffd));
 if(argc==2){Reader book;std::ifstream f(argv[1],std::ios::binary);book.bytes.assign(std::istreambuf_iterator<char>(f),{});assert(!book.bytes.empty());std::cout<<"public-domain book "<<book.bytes.size()<<" bytes "<<paginate(book)<<" pages\n";}
 std::cout<<"ebook core PASS\n";
}
