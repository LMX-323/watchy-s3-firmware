#include "m3u_compat.hpp"
#include <cassert>
#include <string>
#include <cstdio>
using namespace watchy_music;
static void good(const char* input,const char* expect){char line[kM3uLineCap];char out[kM3uPath];assert(std::strlen(input)<sizeof line);std::strcpy(line,input);assert(normalizeM3u(line,out,sizeof out));assert(!std::strcmp(out,expect));}
static void bad(const char* input){char line[kM3uLineCap];char out[kM3uPath];assert(std::strlen(input)<sizeof line);std::strcpy(line,input);assert(!normalizeM3u(line,out,sizeof out)&&!out[0]);}
struct Reader{std::string s;size_t i=0,stop=~size_t(0);Reader(std::string p):s(p){} int read(){return i<s.size()&&i<stop?uint8_t(s[i++]):-1;}size_t position(){return i;}size_t size(){return s.size();}};
int main(){
 good("../Music/test.MP3","/Music/test.MP3");good(".\\..\\Music\\artist\\song.WAV","/Music/artist/song.WAV");good("./Music/test.mp3","/Music/test.mp3");
 good("/Music/专辑/曲目.mp3","/Music/专辑/曲目.mp3");good("Music/artist/song.wav","/Music/artist/song.wav");good("根目录.WAV","/根目录.WAV");good("../其他目录/测试.WaV","/其他目录/测试.WaV");
 good("\xef\xbb\xbf../Music/歌.mp3\r\n","/Music/歌.mp3");good("  ../Music/track with space.wav  \r\n","/Music/track with space.wav");
 for(auto s:{"", "#EXTM3U", "  #EXTINF:50,test", "../../Music/a.mp3", "/../Music/a.mp3", "././test.mp3", ".././test.mp3", "//Music/a.mp3", "Music//a.mp3", "./\\Music/a.mp3", "<foo>.mp3", "Music/.. /a.mp3", "Music/.hidden/track.mp3", "Music/ .hidden/track.mp3", "Music/a.mp3/", "Music/dir. /a.wav", "System Volume Information/a.mp3", "foo/$recycle.bin/a.wav", "foo/FOUND.001/a.mp3", "__MACOSX/a.wav", "C:\\Music\\a.mp3", "http://foo/a.mp3", "file:///Music/a.wav", "foo/bar.txt", "\x7f" "a.mp3", "a\x01" "b.mp3", "foo/\xc0\xaf" "a.mp3", "foo/\xed\xa0\x80" "a.wav", "foo/\xe2\x80\xae" "a.mp3", "foo/\xef\xbb\xbf" "a.mp3"})bad(s);
 std::string p(250,'x');p+=".wav";assert(p.size()==254);std::string pp="/"+p;good(p.c_str(),pp.c_str());p.insert(p.begin(),'x');bad(p.c_str());
 char same[64]="../Music/song.mp3";assert(normalizeM3u(same,same,sizeof same)&&!std::strcmp(same,"/Music/song.mp3"));char out[kM3uName];char small[4];char stem[kM3uName];
 assert(playlistName("中文歌单.M3U8",stem,sizeof stem)&&!std::strcmp(stem,"中文歌单"));assert(!playlistName("../a.m3u8",stem,sizeof stem));assert(!playlistName(".hidden.m3u8",stem,sizeof stem));assert(!playlistName("foo .m3u8",stem,sizeof stem));assert(!playlistName("a.m3u",stem,sizeof stem));
 std::string name(95,'p');name+=".m3u8";assert(name.size()==100&&playlistName(name.c_str(),stem,sizeof stem));name.insert(name.begin(),'p');assert(!playlistName(name.c_str(),stem,sizeof stem));
 assert(copyDisplay("/Music/歌曲.mp3",out,sizeof out)&&!std::strcmp(out,"歌曲.mp3"));assert(copyDisplay("/Music/歌曲.mp3",small,sizeof small)&&!std::strcmp(small,"歌"));assert(!copyDisplay("/Music/\xc0\xaf.mp3",small,sizeof small));
 Reader rd("\xef\xbb\xbf#EXTM3U\r\n#EXTINF:50,title\r\n../Music/A.mp3\n../Music/A.mp3\r\n../Music/B.wav");char line[kM3uLineCap],path[kM3uPath];unsigned valid=0;
 while(readM3uLine(rd,line,sizeof line)==M3uLine::Line){if(normalizeM3u(line,path,sizeof path)){++valid;assert(!std::strcmp(path,valid<=2?"/Music/A.mp3":"/Music/B.wav"));}}assert(valid==3);
 Reader o(std::string(kM3uLineCap+50,'z')+"\nMusic/ok.wav\n");assert(readM3uLine(o,line,sizeof line)==M3uLine::TooLong&&readM3uLine(o,line,sizeof line)==M3uLine::Line&&normalizeM3u(line,path,sizeof path)&&!std::strcmp(path,"/Music/ok.wav"));
 Reader nul(std::string("a\0b.mp3\nMusic/ok.mp3",20));assert(readM3uLine(nul,line,sizeof line)==M3uLine::Invalid);assert(readM3uLine(nul,line,sizeof line)==M3uLine::Line);
 Reader fail("Music/oops.wav");fail.stop=3;assert(readM3uLine(fail,line,sizeof line)==M3uLine::IoError);
 Reader huge(std::string(kM3uDrainLimit+1,'x')+"\nfoo.mp3");assert(readM3uLine(huge,line,sizeof line)==M3uLine::IoError);
 std::puts("PASS M3U8 portable paths/BOM/CRLF/comments/ordered duplicates/UTF8/traversal/system/length/line resync/I/O bounds");
}
