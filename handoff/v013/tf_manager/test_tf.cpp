#include "tf_core.hpp"
#include <cassert>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <sys/resource.h>
#include <signal.h>
using namespace watchy_tf;
static std::string hex(const std::string&s){std::string out(s.size()*2+1,'\0');encode((const uint8_t*)s.data(),s.size(),out.data());out.pop_back();return out;}
static std::string checksum(const std::string&s){char b[9];snprintf(b,sizeof b,"%08lx",(unsigned long)(~crc(~0u,s.data(),s.size())));return b;}
static std::string run(Core& c,std::string cmd,uint32_t t=5){
 std::string response;c.command(cmd.data(),t,[&](const char* s){response=s;});return response;
}
int main(){
 namespace fs=std::filesystem;char tmp[]="/tmp/watchy-tf-core-XXXXXX";assert(mkdtemp(tmp));fs::path dir(tmp);
 const std::string p="/Books/005.斗破苍穹.txt",ph=hex(p),data="Example test text, not a user book";
 auto expect=[&](Core&c,const std::string&x,const std::string&y){auto got=run(c,x);if(got!=y)fprintf(stderr,"expected %s got %s\n",y.c_str(),got.c_str());assert(got==y);};
 assert(!safe("/Books/../bad.txt",false));assert(!safe("/Books\\a.txt",false));assert(!safe("/Books//bad.txt",false));assert(!safe("/Books/.hidden.txt",false));assert(!safe("/Books/AUX~1.txt",false));assert(!safe("/WatchyBookState/state.bin",false));assert(!safe("/System Volume Information/foo.bin",false));assert(!safe("/Books/foo\n.txt",false));assert(safe(p.c_str(),false));assert(safe("/PPGLOG/01234567/R00.BIN",false));assert(safe("/STEPLOG/01234567/C001.BIN",false));
 Core c(tmp);expect(c,"LIST 2f 0","TF ERR SESSION");c.begin(0,1);
 expect(c,"MKDIR "+hex("/Books"),"TF MKDIR OK");expect(c,"MKDIR "+hex("/Books"),"TF ERR MKDIR");
 const std::string put="PUT "+ph+" "+std::to_string(data.size())+" "+checksum(data);
 expect(c,put,"TF PUT OK");
 expect(c,"DATA 0 00000000 "+hex(data),"TF ERR CRC");
 expect(c,"DATA 1 "+checksum(data)+" "+hex(data),"TF ERR OFFSET");
 const std::string payload="DATA 0 "+checksum(data)+" "+hex(data);
 const std::string ack="TF ACK "+std::to_string(data.size());expect(c,payload,ack);expect(c,payload,ack);
 expect(c,"COMMIT","TF VERIFY 0");assert(!fs::exists(dir/p.substr(1)));expect(c,"CHECK","TF COMMIT OK");
 assert(fs::exists(dir/p.substr(1)));expect(c,put,"TF ERR CREATE");
 expect(c,"GET "+ph,"TF GET "+std::to_string(data.size()));
 expect(c,"READ 0","TF DATA 0 "+checksum(data)+" "+hex(data));
 expect(c,"READ 0","TF DATA 0 "+checksum(data)+" "+hex(data));
 expect(c,"READ "+std::to_string(data.size()),"TF END "+checksum(data));
 expect(c,"LIST "+hex("/Books")+" 0","TF ENTRY F "+std::to_string(data.size())+" "+ph);
 expect(c,"LIST "+hex("/Books")+" 1","TF LIST END");
 expect(c,"DEL "+ph+" "+std::to_string(data.size())+" "+checksum(data),"TF ERR SYNTAX/STATE");
 expect(c,"DEL "+ph+" "+std::to_string(data.size())+" 00000000 CONFIRM","TF VERIFY 0");expect(c,"CHECK","TF ERR DELETE CHECK");
 assert(fs::exists(dir/p.substr(1)));
 expect(c,"DEL "+ph+" "+std::to_string(data.size())+" "+checksum(data)+" CONFIRM","TF VERIFY 0");
 expect(c,"CHECK","TF DELETE OK");assert(!fs::exists(dir/p.substr(1)));
 expect(c,put,"TF PUT OK");expect(c,payload,ack);c.end();assert(!fs::exists(dir/p.substr(1)));assert(!c.active());
 c.begin(5,100);expect(c,put,"TF PUT OK");expect(c,payload,ack);
 expect(c,"COMMIT","TF VERIFY 0");
 // collision is checked again under the same exclusive storage lease.
 {std::ofstream o(dir/p.substr(1));o<<"collision";}
 expect(c,"CHECK","TF ERR VERIFY/COMMIT");
 std::ifstream collision(dir/p.substr(1));std::string value;collision>>value;assert(value=="collision");collision.close();
 fs::remove(dir/p.substr(1));
 expect(c,put,"TF PUT OK");expect(c,payload,ack);expect(c,"COMMIT","TF VERIFY 0");
 // Corrupt newly created transaction file before readback; target never published.
 for(auto&f:fs::directory_iterator(dir/"Books"))if(f.path().filename()==".watchy-upload-00000084.part"){std::ofstream o(f.path(),std::ios::trunc);o<<"short";}
 // Use size-derived current transaction instead of assuming counter; find newest part.
 fs::path newest;for(auto&f:fs::directory_iterator(dir/"Books"))if(newest.empty()||f.path().filename()>newest.filename())newest=f.path();
 {std::ofstream o(newest,std::ios::trunc);o<<"short";}
 auto bad=run(c,"CHECK");assert(bad=="TF ERR READBACK"||bad=="TF ERR VERIFY/COMMIT");assert(!fs::exists(dir/p.substr(1)));
 c.end();c.begin(0,200);
 // Resume a verified prefix after disconnect, reject a wrong checksum,
 // and never overwrite an existing target or an unrelated partial file.
 const std::string rp="/Books/resume.txt",rh=hex(rp);
 const std::string first=data.substr(0,9),rest=data.substr(9);
 const std::string putr="PUTR "+rh+" "+std::to_string(data.size())+" "+checksum(data)+" deadbeef0123456789abcdef01234567";
 expect(c,putr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX 0 00000000");expect(c,"CONT 0 00000000","TF CONT OK");
 expect(c,"DATA 0 "+checksum(first)+" "+hex(first),"TF ACK 9");c.end();c.begin(0,300);
 expect(c,putr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX 9 "+checksum(first));
 expect(c,"CONT 9 00000000","TF ERR PREFIX");assert(!fs::exists(dir/rp.substr(1)));
 expect(c,putr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX 9 "+checksum(first));expect(c,"CONT 9 "+checksum(first),"TF CONT OK");
 expect(c,"DATA 9 "+checksum(rest)+" "+hex(rest),"TF ACK "+std::to_string(data.size()));
 expect(c,"COMMIT","TF VERIFY 0");c.end();c.begin(0,301);
 expect(c,putr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX "+std::to_string(data.size())+" "+checksum(data));
 expect(c,"CONT "+std::to_string(data.size())+" "+checksum(data),"TF CONT OK");
 expect(c,"COMMIT","TF VERIFY 0");expect(c,"CHECK","TF COMMIT OK");
 {std::ifstream f(dir/rp.substr(1));std::string x((std::istreambuf_iterator<char>(f)),{});assert(x==data);}
 expect(c,putr,"TF ERR EXISTS");
 // Short legacy token remains explicitly accepted to recover an old part.
 const std::string oldp="/Books/legacy.txt",oldr="PUTR "+hex(oldp)+" "+std::to_string(data.size())+" "+checksum(data)+" deadbeef";
 expect(c,oldr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX 0 00000000");expect(c,"ABORT","TF ABORT OK");
 const fs::path oldfile=dir/"Books/.watchy-resume-deadbeef.part";assert(fs::exists(oldfile));
 const std::string invalid="PUTR "+hex("/Books/bad-token.txt")+" 0 0 deadbeefZ";expect(c,invalid,"TF ERR SYNTAX/STATE");
 // A growing part must never be appended to or published after verification;
 // the final destination remains absent. No automatic removal of the part.
 const std::string growp="/Books/grow.txt",growtoken="00112233445566778899aabbccddeeff";
 const std::string growr="PUTR "+hex(growp)+" "+std::to_string(data.size())+" "+checksum(data)+" "+growtoken;
 const fs::path growfile=dir/"Books"/(".watchy-resume-"+growtoken+".part");
 expect(c,growr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX 0 00000000");expect(c,"CONT 0 00000000","TF CONT OK");
 expect(c,payload,ack);expect(c,"COMMIT","TF VERIFY 0");
 {std::ofstream o(growfile,std::ios::app|std::ios::binary);o<<"extra";}
 expect(c,"CHECK","TF ERR VERIFY/COMMIT");assert(!fs::exists(dir/growp.substr(1))&&fs::file_size(growfile)==data.size()+5);
 // Simulate mutation while a previously persisted prefix is still scanned.
 {std::ofstream o(growfile,std::ios::trunc|std::ios::binary);o<<first;}
 expect(c,growr,"TF VERIFY 0");
 {std::ofstream o(growfile,std::ios::app|std::ios::binary);o<<"changed";}
 expect(c,"CHECK","TF ERR RESUME CHANGED");assert(fs::file_size(growfile)==first.size()+7);
 // Prefix spanning multiple 4096-byte checks, then resume and publish.
 const std::string big(9000,'A'),bigp="/Books/many-checks.txt",bigr="PUTR "+hex(bigp)+" "+std::to_string(big.size())+" "+checksum(big)+" 0123456789abcdef0123456789abcdef";
 expect(c,bigr,"TF VERIFY 0");expect(c,"CHECK","TF PREFIX 0 00000000");expect(c,"CONT 0 00000000","TF CONT OK");
 auto sendRange=[&](size_t from,size_t to){
   for(size_t i=from;i<to;){const std::string part=big.substr(i,std::min<size_t>(Chunk,to-i));expect(c,"DATA "+std::to_string(i)+" "+checksum(part)+" "+hex(part),"TF ACK "+std::to_string(i+part.size()));i+=part.size();}
 };
 sendRange(0,5001);c.end();c.begin(0,501);
 expect(c,bigr,"TF VERIFY 0");expect(c,"CHECK","TF VERIFY 4096");expect(c,"CHECK","TF PREFIX 5001 "+checksum(big.substr(0,5001)));
 expect(c,"CONT 5001 "+checksum(big.substr(0,5001)),"TF CONT OK");sendRange(5001,big.size());
 expect(c,"COMMIT","TF VERIFY 0");expect(c,"CHECK","TF VERIFY 4096");expect(c,"CHECK","TF VERIFY 8192");expect(c,"CHECK","TF COMMIT OK");
 assert(fs::file_size(dir/bigp.substr(1))==big.size());
 // Exact archive/existing-target readback must not confirm a file growing
 // after the original GET length was observed.
 expect(c,"GET "+hex(bigp),"TF GET "+std::to_string(big.size()));
 for(size_t i=0;i<big.size();){const auto part=big.substr(i,Chunk);expect(c,"READ "+std::to_string(i),"TF DATA "+std::to_string(i)+" "+checksum(part)+" "+hex(part));i+=part.size();}
 {std::ofstream o(dir/bigp.substr(1),std::ios::app|std::ios::binary);o<<"tail";}
 expect(c,"READ "+std::to_string(big.size()),"TF ERR READ END");assert(fs::file_size(dir/bigp.substr(1))==big.size()+4);
 c.end();c.begin(0,550);
 // Force a genuine storage short write / buffered sync failure.
 struct rlimit before{};assert(getrlimit(RLIMIT_FSIZE,&before)==0);auto lim=before;lim.rlim_cur=1;signal(SIGXFSZ,SIG_IGN);assert(setrlimit(RLIMIT_FSIZE,&lim)==0);
 expect(c,put,"TF PUT OK");expect(c,payload,ack);auto failed=run(c,"COMMIT");
 assert(setrlimit(RLIMIT_FSIZE,&before)==0);assert(failed=="TF ERR SYNC/READBACK");assert(!fs::exists(dir/p.substr(1)));
 assert(c.expired(IdleMs+10));c.end();
 c.begin(0xfffffff0,1);assert(!c.expired(12));assert(c.expired(IdleMs+12));c.end();
 c.begin(10,1);for(uint32_t t=10000;t<MaxMs;t+=10000)run(c,"ABORT",t);assert(c.expired(MaxMs+11));c.end();
 fs::remove_all(dir);puts("TF native: transfer/CRC/duplicate packet/short sync/collision/path/delete/timeout/disconnect passed");
}
