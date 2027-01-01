from pathlib import Path
import shutil

def install(root):
    t=Path(root)/'Zhiyu';here=Path(__file__).parent
    for n in ('batch_schedule.hpp','batch_format.hpp','batch_storage.hpp','batch_view.hpp'):shutil.copy2(here/n,t/n)
    def patch(path,a,b):
        s=path.read_text(encoding='utf8')
        if s.count(a)!=1:raise ValueError(f'{path.name}: batch anchor {s.count(a)} {a[:80]!r}')
        path.write_text(s.replace(a,b,1),encoding='utf8')
    p=t/'Zhiyu.ino'
    def edit(a,b):patch(p,a,b)
    patch(t/'audio_bus.hpp','{None,Recorder,Music}','{None,Recorder,Music,HealthStorage}')
    edit('#include "music_view.hpp"','#include "music_view.hpp"\n#include "batch_storage.hpp"\n#include "batch_view.hpp"\n#include <esp_random.h>')
    edit('void action(uint8_t mask){',(here/'batch_entry.inc').read_text(encoding='utf8')+'\nvoid action(uint8_t mask){')
    edit('  if(!mask || (mask&(mask-1)) || (mask&0xf0u) || renderFault || panel.fault())return;', '  if(!mask || (mask&(mask-1)) || (mask&0xf0u) || renderFault || panel.fault())return;\n  if(batchButton(mask))return;')
    edit('  if(recorder.inhibitsSleep()&&strcmp(b,"STATUS"))','  if(batchCommand(b))return;\n  if(ppgBatch.active()||ppgBatchLease){Serial.println("PPG BATCH active; use PPG BATCH STOP/STATUS");return;}\n  if(recorder.inhibitsSleep()&&strcmp(b,"STATUS"))')
    edit('      if(musicNameCommand(buf)){sleep.activity();}', '      if(ppgBatch.active()||ppgBatchLease){commandLine(buf);sleep.activity();}\n      else if(musicNameCommand(buf)){sleep.activity();}')
    edit('  const bool phoneClockAllowed=enabled','  const bool phoneClockAllowed=!ppgBatch.active()&&enabled')
    edit('  healthBackgroundTick(epoch);','  batchPreTick();\n  healthBackgroundTick(epoch);\n  batchTick();')
    edit('const bool idle=!facePicker.busy()&&!healthRuntime.capture().sleepBlocked()', 'const bool idle=!ppgBatch.active()&&!ppgBatchLease&&!facePicker.busy()&&!healthRuntime.capture().sleepBlocked()')
    edit('return enabled&&!renderFault&&!panel.fault()&&!patternMode&&nav.state().page==mite::Page::Home&&','return !ppgBatch.active()&&enabled&&!renderFault&&!panel.fault()&&!patternMode&&nav.state().page==mite::Page::Home&&')
    edit('      else if(nav.state().page==mite::Page::Settings)\n        r=renderSettingsList','      else if(nav.state().page==mite::Page::Health&&ppgBatch.visible())r=renderBatch(ppgBatch,batchCommon()&&batchPower(),frame);\n      else if(nav.state().page==mite::Page::Settings)\n        r=renderSettingsList')
