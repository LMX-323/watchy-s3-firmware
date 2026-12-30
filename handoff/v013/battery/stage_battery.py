"""Three bar real-battery state; no synthetic percentage, no vendor archive edits."""
def install(src):
    def edit(p,a,b):
        s=p.read_text()
        if s.count(a)!=1:raise SystemExit("Battery source drift: "+a)
        p.write_text(s.replace(a,b))
    edit(src/'portable/firmware_core.hpp','    bool batteryKnown{};',
         '    bool batteryBarsKnown{}; uint8_t batteryBars{}; // measured-voltage band, not SOC\n    bool batteryKnown{};')
    edit(src/'ui/mite_theme_stockface/home.cpp',
         ' if(s.batteryKnown&&s.batteryPct<=100){projectedBatteryPct=s.batteryPct;stock.drawBattery();}',
         ''' if(s.batteryBarsKnown&&s.batteryBars<=3){
  mDisplay.drawBitmap(151,74,battery,37,21,FOREGROUND_COLOR);
  mDisplay.fillRect(156,79,28,11,BACKGROUND_COLOR);
  for(uint8_t i=0;i<s.batteryBars;++i)
   mDisplay.fillRect(156+10*i,79,8,11,FOREGROUND_COLOR);
 }else if(s.batteryKnown&&s.batteryPct<=100){projectedBatteryPct=s.batteryPct;stock.drawBattery();}''')
