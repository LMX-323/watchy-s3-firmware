#include "music_view.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
struct Mock {
 enum class View{Hub,Lists,Tracks,Playing,Create};
 View v=View::Hub;unsigned idx=0,n=16;
 bool longest=false;char name[watchy_music::kName]{}, line[watchy_music::kName]{}, stat[32]{};
 View view() const{return v;}
 const char*title()const{return name;}
 unsigned focus()const{return idx;}
 unsigned count()const{return n;}
 const char*item(unsigned i){if(longest){std::memset(line,'W',sizeof line-1);line[sizeof line-1]=0;}else std::snprintf(line,sizeof line,"%02u %s",i+1,"歌单奇妙麒麟龘犇ABCDEFGHIJKLMNOPQRSTUVWXYZ");return line;}
 const char*status()const{return stat;}
};
static void check(Mock&m,unsigned expectedFocused,bool dynamic){
 watchy::hal::Frame f;
 const auto r=lab::renderMusic(m,f);
 std::printf("page=%u focus=%u/%u rendered=%d clip=%lu missing=%lu fallback=%lu forbidden=%lu\n",unsigned(m.v),m.idx,m.n,r.rendered,(unsigned long)r.clippedPixels,(unsigned long)r.missingStaticGlyphs,(unsigned long)r.fallbackDynamicGlyphs,(unsigned long)r.forbiddenCalls);
 assert(r.rendered&&r.clippedPixels==0&&r.missingStaticGlyphs==0&&r.forbiddenCalls==0);
 if(dynamic)assert(r.fallbackDynamicGlyphs>0);
 if(expectedFocused<4){unsigned y=65+24*expectedFocused;assert(f.ink(8,y)&&f.ink(190,y));}
}
int main(){
 Mock m;std::strncpy(m.name,"自定义歌单奇妙麒麟龘犇ABCDEFGHIJKLMNOPQRSTUVWXYZ",sizeof m.name-1);
 std::strncpy(m.stat,"STATUS-最大长度1234567890123",sizeof m.stat-1);
 for(auto v:{Mock::View::Hub,Mock::View::Lists,Mock::View::Tracks}){
  m.v=v;m.n=16;for(unsigned i=0;i<m.n;++i){m.idx=i;check(m,i<4?i:3,true);}
  m.n=0;m.idx=0;check(m,4,true);
 }
 m.v=Mock::View::Playing;check(m,4,true);
 m.v=Mock::View::Create;check(m,4,false);
 m.longest=true;std::memset(m.name,'W',sizeof m.name-1);m.name[sizeof m.name-1]=0;std::memset(m.stat,'W',sizeof m.stat-1);m.stat[sizeof m.stat-1]=0;
 m.v=Mock::View::Tracks;m.n=24;for(unsigned i=0;i<m.n;++i){m.idx=i;check(m,i<4?i:3,false);}
 m.v=Mock::View::Playing;check(m,4,false);
 std::puts("Music native renderer paging + dynamic fallback + maximum-length ASCII OK");
}
