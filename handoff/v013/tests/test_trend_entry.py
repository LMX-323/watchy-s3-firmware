#!/usr/bin/env python3
"""Compile the actual emitted trendStop/trendService/command/key paths with fake events.
No Arduino, USB, TF, physical gate or device operation. The worker is deliberately
not run; completions are injected to exercise pending/unconsumed races.
"""
import ast,os,pathlib,re,subprocess,sys,tempfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'battery'))
import stage_persist,stage_trend

def emitted(path):
    a=ast.parse((ROOT/'battery/stage_log.py').read_text());parts=['#include "battery_runtime.hpp"','    wasBusy=panel.busy();']
    for n in ast.walk(a):
        if isinstance(n,ast.Call) and isinstance(n.func,ast.Name) and n.func.id=='edit':
            try:parts.append(ast.literal_eval(n.args[1]))
            except (ValueError,SyntaxError):pass
    path.write_text('\n'.join(parts));stage_persist.patch_entry(path);stage_trend.patch_entry(path);return path.read_text()

def function(s,anchor):
    begin=s.index(anchor);brace=s.index('{',begin);depth=0;quoted=False;escaped=False
    for i in range(brace,len(s)):
        c=s[i]
        if quoted:
            if escaped:escaped=False
            elif c=='\\':escaped=True
            elif c=='"':quoted=False
        elif c=='"':quoted=True
        elif c=='{':depth+=1
        elif c=='}':
            depth-=1
            if not depth:return s[begin:i+1]
    raise AssertionError(anchor)

PRE=r'''
#include <cassert>
#include <atomic>
#include <cstdio>
#include <string>
#include <cstring>
#include "battery_trend.hpp"
#include "battery_tf_probe.hpp"
using namespace lab;
#define RTC_NOINIT_ATTR
#define WATCHY_BAT_TREND_PROOF_EPOCH 0
#define WATCHY_BAT_TREND_PROOF_SEED 0
#define WATCHY_BAT_TREND_PROOF_CRC 0
#define WATCHY_BAT_SD_ENABLE40_LOW 0
namespace lab {namespace batpersist {struct FileIO{static constexpr bool tfLifecycleSafe(){return false;}};}}
#define pdPASS 1
static uint32_t ms=0;static uint64_t wall=1800000000;static unsigned samples=0,sleeps=0,keyDispatch=0;
uint32_t millis(){return ms;}
struct MockSerial {std::string log;void println(const char*x){log+=x;log+='\n';}template<class... A>void printf(const char*f,A...a){char b[512];snprintf(b,sizeof b,f,a...);log+=b;}} Serial;
struct MockSleep {bool usb=true,clear=false;bool usbConnected(){return usb;}bool batteryUsbClear(){return clear&&!usb;}uint64_t epoch(){return wall;}void tryTerminalSleep(bool){++sleeps;}} sleep;
bool batteryLogLoadOK(){return true;}bool batteryIdle(){return true;}
struct Runtime{template<class C>bool logRead(C c,batlog::Sample&,bool){if(!c())return false;++samples;return true;}}batteryRuntime;
struct Power{struct Stats{uint64_t awake=0,deepWindow=0;};Stats status(uint32_t){return {};}}powerLedger;
uint16_t powerMask(){return 0;} int esp_reset_reason(){return 0;}int esp_sleep_get_wakeup_cause(){return 0;}
void trendWorker(void*){} int xTaskCreate(void(*)(void*),const char*,unsigned,void*,int,void*){return pdPASS;}
'''
POST=r'''
static void reset(){trendJob.store(JIdle);trendClear();trendHung=false;trendStopCookie=trendStopCheck=0;sleep.usb=true;sleep.clear=false;ms=0;tfAuthAt=trendAuthAt=0;wall=1800000000;samples=sleeps=keyDispatch=0;Serial.log.clear();}
static void shift(unsigned sec,bool usb){ms=sec*1000;wall=1800000000+sec;sleep.usb=usb;}
static void arm(){TrendWork w{};w.op=TrendJob::Begin;w.session.epoch=w.session.last=uint32_t(wall);w.session.minutes=1;w.session.nonce=5;w.session.nonce2=6;w.session.checksum=battrend::seal(w.session);assert(trendStart(w,30000));}
static void complete(uint8_t status=JOK){trendJob.store(status);trendService(wall);}
static void cancelEnd(unsigned reason){assert(trendWork.op==TrendJob::End&&trendJob.load()==JPending&&trendStopping);assert(trendWork.reason==reason);assert(samples==0);assert(Serial.log.find("ARMED")==std::string::npos);complete();assert(!trendActive());}
int main(){
 reset();arm();stopCmd("BAT TREND STOP");assert(beginControl.cancelled);complete();cancelEnd(unsigned(batlog::End::User));
 reset();arm();keyCmd(1);assert(beginControl.cancelled);complete();cancelEnd(unsigned(batlog::End::User));
 reset();arm();trendJob.store(JOK);stopCmd("BAT TREND STOP");keyCmd(2);trendService(wall);cancelEnd(unsigned(batlog::End::User));
 reset();arm();stopCmd("BAT TREND STOP");complete(JFail);assert(!trendActive()&&trendJob.load()==JIdle&&samples==0);
 reset();arm();stopCmd("BAT TREND STOP");shift(31,true);trendService(wall);assert(trendHung&&!trendActive()&&sleeps==1&&samples==0);
 reset();arm();shift(1,false);trendService(wall);assert(beginControl.offline);shift(9,true);trendService(wall);complete();cancelEnd(unsigned(batlog::End::Usb));
 reset();arm();complete();assert(trendActive()&&!trendSession.offline);shift(1,false);trendService(wall);assert(trendActive()&&trendSession.offline);shift(9,true);trendService(wall);assert(trendStopping&&trendWork.op==TrendJob::End&&trendWork.reason==unsigned(batlog::End::Usb));shift(10,false);complete();assert(!trendActive()&&samples==0);
 reset();arm();complete();shift(1,false);trendService(wall);sleep.clear=true;shift(25,false);trendService(wall);assert(trendWork.op==TrendJob::Row&&samples==1);shift(26,true);trendService(wall);assert(trendStopping);complete();assert(trendWork.op==TrendJob::End&&trendWork.reason==unsigned(batlog::End::Usb));complete();assert(!trendActive()&&samples==1);
 reset();arm();complete();shift(1,false);trendService(wall);trendSession.wakeWall=uint32_t(wall);trendSession.seq=9;trendSession.checksum=battrend::seal(trendSession);assert(battrend::recover(trendSession,true,9,uint32_t(wall+60)));shift(61,false);trendBootWall=uint32_t(wall);trendBootMs=ms;trendService(wall);assert(!trendStopping&&trendActive());shift(62,true);trendService(wall);assert(trendStopping&&trendWork.op==TrendJob::End);complete();assert(!trendActive());
 reset();arm();complete();shift(1,true);trendService(wall);assert(!trendStopping&&!trendSession.offline);shift(120,true);trendService(wall);assert(trendWork.op==TrendJob::End&&trendWork.reason==unsigned(batlog::End::Limit));
 reset();{TrendWork w{};w.op=TrendJob::Probe;assert(trendStart(w,12000));keyCmd(4);assert(keyDispatch==1);shift(13,true);trendService(wall);assert(trendHung&&sleeps==0);shift(14,false);trendService(wall);assert(sleeps==0);keyCmd(4);assert(keyDispatch==2);shift(15,true);complete();assert(trendHung&&sleeps==0);keyCmd(4);assert(keyDispatch==3);}
 reset();{TrendWork w{};w.op=TrendJob::Probe;assert(trendStart(w,12000));trendJob.store(JOK);keyCmd(4);assert(keyDispatch==1);trendService(wall);assert(trendJob.load()==JIdle);keyCmd(4);assert(keyDispatch==2);}
 puts("PASS probe timeout does not sleep during worker cleanup, genuine keys dispatch pending/completed/returned");
 puts("PASS emitted entry: pending STOP/key, completed race, Begin fail/timeout, pre-first-sample reconnect, pending Row reconnect, trusted deep resume, initial connected deadline");
}
'''
with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d);s=emitted(d/'entry.ino');a=s.index('RTC_NOINIT_ATTR battrend::Session trendSession;');b=s.index('bool persistentRequested()',a)
    # Globals until end of the injected latch function; fixture anchors can be in arbitrary AST order.
    tail=function(s,'void trendLatch()');b=s.index(tail,a)+len(tail)
    globals_=s[a:b]
    stop=re.search(r'if\(!strcmp\(b,"BAT TREND STOP"\)\)\{[^\n]+\}',s).group()
    key=re.search(r'if\(mask&&\(trendActive\(\)\|\|[^\n]+?\{trendStop\([^\n]+?return;\}',s).group()
    guard=re.search(r'if\(\(trendJob.load\(\)!=JIdle\|\|trendHung\)&&trendWork.op!=TrendJob::Probe\)return;',s).group()
    cpp=PRE+globals_+'\n'+function(s,'bool trendStart(')+'\n'+function(s,'void trendStop(unsigned why')+'\n'+function(s,'bool trendService(')+'\nvoid stopCmd(const char*b){'+stop+'}\nvoid keyCmd(unsigned mask){'+key+guard+'++keyDispatch;}\n'+POST
    src=d/'entry.cpp';src.write_text(cpp);exe=d/('entry.exe' if os.name=='nt' else 'entry');subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Wextra','-Werror','-I',str(ROOT/'Zhiyu'),str(src),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)

