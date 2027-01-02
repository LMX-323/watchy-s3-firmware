#define WATCHY_EBOOK_HOST_TEST 1
#include "ebook_runtime.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace watchy_ebook;
int main(){
 auto root=std::filesystem::path(watchy_music::hostRoot());auto folder=root/"Books";
 std::filesystem::create_directory(folder);assert(!std::filesystem::exists(folder/"synthetic.txt"));
 std::ofstream(folder/"synthetic.txt")<<"这是用于测试的示例文字。\n下一段。";
 std::ofstream(folder/"synthetic.txt.wci")<<"corrupt index";
 std::ofstream(folder/"unrelated.keep")<<"must remain";
 watchy_audio::Lease lease;Runtime r(lease);r.prepareEnter();assert(r.poll(true,true));assert(r.poll(true,true));assert(r.count()==1);
 assert(std::string(r.item(0))=="synthetic"&&std::string(r.subtitle(0)).find("这是")!=std::string::npos);
 assert(r.key(1,true,true)&&r.screen()==Screen::Detail);
 assert(std::string(r.detailText())=="章节与字数未知");r.key(8,true);r.key(1,true);assert(r.screen()==Screen::Detail);
 r.key(8,true);r.key(8,true);r.key(1,true);assert(r.screen()==Screen::Delete&&std::filesystem::exists(folder/"synthetic.txt"));
 r.key(1,true);assert(r.screen()==Screen::Detail&&std::filesystem::exists(folder/"synthetic.txt"));
 for(unsigned i=0;i<3;++i)r.key(8,true);r.key(1,true);assert(r.screen()==Screen::Delete);
 r.key(8,true);r.key(1,true);assert(r.screen()==Screen::Shelf&&!std::filesystem::exists(folder/"synthetic.txt"));
 assert(std::filesystem::exists(folder/"synthetic.txt.wci")&&std::filesystem::exists(folder/"unrelated.keep"));
 r.reset();assert(lease.owner()==watchy_audio::Owner::None);std::cout<<"no index snippet, corrupt sidecar, confirmed synthetic TXT-only delete PASS\n";
}
