#include "battery_tf_raw.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace lab;
int main(int argc,char**argv){assert(argc==2);const char*s=argv[1];
 if(!strcmp(s,"no-card"))fake.cardError=123;else if(!strcmp(s,"read-fail"))fake.readError=124;else if(!strcmp(s,"slot-fail"))fake.slotError=125;else if(!strcmp(s,"host-fail"))fake.hostError=126;else if(!strcmp(s,"alloc-fail"))fake.allocFail=true;else if(!strcmp(s,"cleanup-fail"))fake.deinitError=127;else if(!strcmp(s,"power-fail"))fake.powerError=128;
 batprobe::RawSD raw;fake.keyPressed=false;auto r=batprobe::probe(raw);assert(fake.global==0&&fake.keyInput&&!fake.powerOutput);fake.keyPressed=true;assert(fake.keyInput&&fake.keyPressed);fake.keyPressed=false;assert(fake.keyInput&&!fake.keyPressed);
 if(!strcmp(s,"ok")){assert(!r.error&&!r.releaseError&&r.card&&fake.slots==1);batprobe::RawSD again;assert(!batprobe::probe(again).error);assert(fake.slots==2);}
 else if(!strcmp(s,"slot-fail")){assert(r.error==125&&r.releaseError&&fake.slots==0&&fake.resets==3);batprobe::RawSD again;assert(batprobe::probe(again).error==ESP_ERR_INVALID_STATE);assert(fake.resets==3);}
 else if(!strcmp(s,"host-fail")){assert(r.error==126&&fake.slots==0&&fake.resets==0);batprobe::RawSD again;assert(batprobe::probe(again).error==ESP_ERR_INVALID_STATE);}
 else if(!strcmp(s,"cleanup-fail")){assert(r.error==127&&r.releaseError==127&&fake.slots==1&&fake.resets==3);batprobe::RawSD again;assert(batprobe::probe(again).error==ESP_ERR_INVALID_STATE);}
 else if(!strcmp(s,"power-fail")){assert(r.error==128&&fake.slots==0&&!fake.powerOutput);}
 else {assert(r.error&&fake.slots==1&&!r.releaseError);}
 #if WATCHY_BAT_SD_ENABLE40_LOW == 1
 assert(fake.powerWrites>0&&!fake.powerOutput);
 #else
 assert(fake.powerWrites==0);
 #endif
 printf("PASS %s: slot1-only, GPIO0 input and press/release intact, GPIO40 restored or untouched\n",s);
}
