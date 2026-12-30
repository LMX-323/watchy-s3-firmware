"""Stage-only Wi-Fi entry hooks. Does not edit original source or hardware."""
from pathlib import Path
def install(target):
    # Consumer must pass these flags in compiler.c.elf.extra_flags; required
    # __real references make omitted wrappers fail the link.
    (target.parent/'wifi_link_flags.txt').write_text('-Wl,--wrap=nvs_flash_init,--wrap=nvs_open,--wrap=nvs_open_from_partition,--wrap=nvs_flash_init_partition,--wrap=nvs_flash_init_partition_ptr,--wrap=nvs_flash_erase,--wrap=nvs_flash_erase_partition,--wrap=nvs_flash_erase_partition_ptr')
    return '-DWATCHY_WIFI_RUNTIME=1'
def patch_entry(path):
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('WiFi source drift: '+a[:100])
        text=text.replace(a,b)
    edit('#include "maintenance_view.hpp"','#include "maintenance_view.hpp"\n#ifdef WATCHY_WIFI_RUNTIME\n#include "wifi_runtime.hpp"\n#endif')
    edit('SleepRuntime sleep;','SleepRuntime sleep;\n#ifdef WATCHY_WIFI_RUNTIME\nWifiRuntime wifiOwner;\n#endif')
    edit('  action(sleep.pollKeys());','''#ifdef WATCHY_WIFI_RUNTIME
  if(wifiOwner.tick())dirty=true;
  if((renderFault||panel.fault())&&wifiOwner.awakeRequired()&&wifiOwner.phase()!=WifiPhase::Error)wifiOwner.stop();
#endif
  action(sleep.pollKeys());''')
    # Replace only serial decoder to keep all legacy commands and status.
    start=text.index('void input(){')
    end=text.index('\n}',start)+2
    old=text[start:end]
    if 'static char buf[32]' not in old:raise SystemExit('WiFi serial input anchor drift')
    new='''void input(){
#ifdef WATCHY_WIFI_RUNTIME
  // One bounded line, no partial command processing, wipe entire storage after
  // completion, overflow, disconnect or a one-second inter-byte timeout.
  static char buf[201];static unsigned n=0;static bool overflow=false;
  static uint32_t lastByte=0;
  if((n||overflow)&&(!sleep.usbConnected()||uint32_t(millis()-lastByte)>1000u)){
    wifiWipe(buf,sizeof buf);n=0;overflow=false;
  }
  for(unsigned k=0;k<64&&Serial.available();++k){
    int c=Serial.read();lastByte=millis();
    if(c=='\\r')continue;
    if(c!='\\n'){
      if(c==0||n>=sizeof buf-1){overflow=true;wifiWipe(buf,sizeof buf);}
      else if(!overflow)buf[n++]=char(c);
      continue;
    }
    if(!overflow&&n){
      buf[n]=0;
      if(wifiOwner.consumeLine(buf,sleep.usbConnected())){dirty=true;sleep.activity();}
      else if(n<32)commandLine(buf); // preserve legacy command length
    }
    wifiWipe(buf,sizeof buf);n=0;overflow=false;
  }
#else
'''+old[len('void input(){'): -1]+'''#endif
}'''
    text=text[:start]+new+text[end:]
    # Existing BLE stage also wraps render: insert observations into both mutually
    # exclusive variants, retaining all BLE data and options.
    ble='        obs.ble=mite_stockface::RadioObservation(bleOwner.observationKnown(),bleOwner.radioOn(),bleOwner.observationKnown(),state.bleConnected);'
    if ble in text:
        edit(ble,ble+'''
#ifdef WATCHY_WIFI_RUNTIME
        obs.wifi=mite_stockface::RadioObservation(wifiOwner.observationKnown(),wifiOwner.radioOn(),wifiOwner.observationKnown(),wifiOwner.connected());
#endif''')
    old='      else r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options);'
    edit(old,'''#ifdef WATCHY_WIFI_RUNTIME
      else {
        mite_stockface::Observations obs{};
        obs.wifi=mite_stockface::RadioObservation(wifiOwner.observationKnown(),wifiOwner.radioOn(),wifiOwner.observationKnown(),wifiOwner.connected());
        r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options,mite_zh::PairingObservation::Unknown,obs);
      }
#else
'''+old+'''
#endif''')
    if '&&!bleOwner.awakeRequired()' in text:
        edit('      &&!bleOwner.awakeRequired()','''      &&!bleOwner.awakeRequired()
#endif
#ifdef WATCHY_WIFI_RUNTIME
      &&!wifiOwner.awakeRequired()''')
    else:
        edit('const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive();','''const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()
#ifdef WATCHY_WIFI_RUNTIME
      &&!wifiOwner.awakeRequired()
#endif
      ;''')
    # USB status is deliberately constant and never exposes credentials/IP.
    edit('  sleep.status();','''#ifdef WATCHY_WIFI_RUNTIME
  Serial.printf("wifi_phase=%u wifi_known=%u wifi_enabled=%u wifi_ip_ready=%u\\n",
    unsigned(wifiOwner.phase()),unsigned(wifiOwner.observationKnown()),unsigned(wifiOwner.radioOn()),unsigned(wifiOwner.connected()));
#endif
  sleep.status();''')
    path.write_text(text)
