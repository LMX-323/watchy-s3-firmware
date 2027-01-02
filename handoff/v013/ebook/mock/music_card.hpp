#pragma once
// Host-only TF shim rooted in an explicitly provided private temporary folder.
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include <cstdlib>
#include <cstdint>
#include <cassert>
namespace fs=std::filesystem;
inline uint32_t fakeMillis=0;
inline uint32_t millis(){return fakeMillis;}
class File {
 struct S{fs::path p;std::ifstream in;std::vector<fs::path> children;size_t at=0;bool dir=false;};
 std::shared_ptr<S> s_;
public:
 File()=default;
 explicit File(fs::path p){if(!fs::exists(p))return;s_=std::make_shared<S>();s_->p=p;s_->dir=fs::is_directory(p);if(s_->dir){for(auto&e:fs::directory_iterator(p))s_->children.push_back(e.path());}
 else{s_->in.open(p,std::ios::binary);if(!s_->in)s_.reset();}}
 explicit operator bool()const{return bool(s_);}
 bool isDirectory()const{return s_&&s_->dir;}
 size_t size()const{return s_&&!s_->dir?fs::file_size(s_->p):0;}
 const char* name()const{return s_?s_->p.c_str():"";}
 File openNextFile(){if(!s_||s_->at>=s_->children.size())return {};return File(s_->children[s_->at++]);}
 bool seek(size_t at){if(!s_||s_->dir)return false;s_->in.clear();s_->in.seekg(at);return bool(s_->in);}
 size_t read(uint8_t*p,size_t n){if(!s_||s_->dir)return 0;s_->in.read((char*)p,n);return s_->in.gcount();}
 void close(){s_.reset();}
};
namespace watchy_music{
inline const char* hostRoot(){auto p=std::getenv("EBOOK_TEST_ROOT");assert(p&&*p&&fs::is_directory(p));return p;}
class Card{
 bool on_=false;
 static fs::path path(const char*p){return std::string(hostRoot())+p;}
public:
 bool begin(){on_=true;return true;}bool end(){on_=false;return true;}bool unsafe()const{return false;}
 File open(const char*p){return on_?File(path(p)):File();}
 bool exists(const char*p){return on_&&fs::exists(path(p));}
 bool mkdir(const char*p){return on_&&fs::create_directory(path(p));}
};
}
