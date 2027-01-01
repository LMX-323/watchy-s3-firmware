// Engineering-only owner; never auto-starts after reset or ordinary sleep.
ppgbatch::Schedule ppgBatch;
ppgbatch::Storage ppgBatchStorage;
uint32_t ppgBatchId=0,ppgBatchElapsed=0;uint64_t ppgBatchUtc=0;
bool ppgBatchLease=false,ppgBatchStorageAcked=false,ppgBatchFatalAfterSave=false,ppgBatchReadyShown=false;
bool batchCommon(){
 return enabled&&!renderFault&&!panel.fault()&&!patternMode&&!facePicker.busy()&&!sleep.menuBackChord()&&
  !stepSchedule.enabled()&&!ppgSchedule.interval()&&!stepRuntime.running()&&!stepRuntime.unsafe()&&!weatherBusy()&&
  !bleOwner.awakeRequired()&&!wifiOwner.awakeRequired()&&!musicRuntime.active()&&!recorder.inhibitsSleep()&&
  !timingOwner.running()&&!timingOwner.watching()&&!timingOwner.armed()&&timingOwner.event()==timing::Event::None&&
  (watchyAudioLease.owner()==watchy_audio::Owner::None||(ppgBatchLease&&watchyAudioLease.owner()==watchy_audio::Owner::HealthStorage));
}
bool batchPower(){return ppgBatch.wired()?sleep.usbConnected():sleep.batteryUsbClear()&&state.batteryBarsKnown&&state.batteryBars>0&&state.batteryEstimateKnown&&!state.batteryEstimateSaturated&&state.batteryEstimatePct>=20;}
bool batchCanStart(){return batchCommon()&&batchPower()&&sleep.timeValid()&&!healthRuntime.awakeRequired()&&!ppgBatchStorage.pending()&&
 nav.state().page==mite::Page::Health&&!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision&&ESP.getFreeHeap()>=48000;}
void batchAbort(ppgbatch::Fault why){
 if(!ppgBatch.active()&&!ppgBatchLease)return;
 const bool executing=ppgBatch.executing();ppgBatch.stop(why);
 if(executing&&healthRuntime.active())healthRuntime.cancel(millis());
 healthRuntime.capture().clear();healthManualActive=healthBackgroundActive=false;dirty=true;
}
bool batchMeasure(){
 const auto now=millis();ppgBatchUtc=sleep.epoch();ppgBatchElapsed=ppgBatch.elapsed(now);
 if(!healthRuntime.capture().armBatchTrial(now,ppgBatch.wired())||!healthRuntime.start(now,true,true,ppg::AdcChoice::Auto)){
  batchAbort(ppgbatch::Fault::Capture);return false;}
 healthManualActive=healthBackgroundActive=false;syncHealth();dirty=true;return true;
}
void batchPreTick(){
 const auto before=ppgBatch.phase();ppgBatch.observe(millis(),sleep.usbConnected(),batchCommon()&&batchPower());
 if(before!=ppgBatch.phase()){dirty=true;if(ppgBatch.phase()==ppgbatch::Phase::Fault){if(healthRuntime.active())healthRuntime.cancel(millis());healthRuntime.capture().clear();healthManualActive=healthBackgroundActive=false;}}
}
void batchTick(){
 using P=ppgbatch::Phase;const auto now=millis();
 if(ppgBatchLease&&!ppgBatchStorageAcked&&!ppgBatchStorage.busy()){
  const int result=ppgBatchStorage.collect();if(result){ppgBatchStorageAcked=true;if(!ppgBatchStorage.locked()){watchyAudioLease.release(watchy_audio::Owner::HealthStorage);ppgBatchLease=false;}
   if(ppgBatch.phase()==P::Write){ppgBatch.written(now,result>0);if(result>0&&ppgBatchFatalAfterSave)ppgBatch.stop(ppgbatch::Fault::Capture);}dirty=true;
  }
 }
 if(ppgBatch.phase()==P::Ready&&nav.state().page==mite::Page::Health){const bool ready=batchCommon()&&batchPower();if(ready!=ppgBatchReadyShown){ppgBatchReadyShown=ready;dirty=true;}}
 if(ppgBatch.phase()==P::Sample&&!healthRuntime.active()){
  auto& cap=healthRuntime.capture();const bool safe=!healthRuntime.awakeRequired()&&cap.batchReady()&&batchCommon()&&batchPower();
  if(!ppgBatch.terminal(now,safe)){cap.clear();dirty=true;return;}
  const auto fail=ppg::Failure(cap.meta().failure);const auto detail=ppg::TimingDetail(cap.meta().timing);
  ppgBatchFatalAfterSave=fail==ppg::Failure::Driver||fail==ppg::Failure::Unavailable||fail==ppg::Failure::LowBattery||fail==ppg::Failure::StopUnverified||fail==ppg::Failure::Cancelled||(fail==ppg::Failure::Timing&&(detail==ppg::TimingDetail::StatusRead||detail==ppg::TimingDetail::PointerRead||detail==ppg::TimingDetail::FifoRead));
  if(!watchyAudioLease.acquire(watchy_audio::Owner::HealthStorage)){batchAbort(ppgbatch::Fault::Unsafe);return;}
  ppgBatchLease=true;ppgBatchStorageAcked=false;
  if(!ppgBatchStorage.launch(cap,ppgBatchId,ppgBatch.round(),ppgBatchElapsed,ppgBatchUtc)){
   if(!ppgBatchStorage.pending()){watchyAudioLease.release(watchy_audio::Owner::HealthStorage);ppgBatchLease=false;}
   batchAbort(ppgbatch::Fault::WriteFailed);return;
  }
  cap.clear();dirty=true;
 }
 if(ppgBatch.due(now)&&batchCanStart()&&ppgBatch.startNext(now,sleep.usbConnected(),true)){batchMeasure();}
}
bool batchButton(uint8_t mask){
 using P=ppgbatch::Phase;
 if(!mask||!ppgBatch.visible())return false;
 if(ppgBatch.phase()==P::Ready&&nav.state().page==mite::Page::Health&&mask==1){
  if(batchCanStart()&&ppgBatch.startFirst(millis(),sleep.usbConnected(),true))batchMeasure();else dirty=true;return true;
 }
 if(ppgBatch.executing()){batchAbort(ppgbatch::Fault::Cancelled);return true;}
 if(nav.state().page==mite::Page::Health&&mask==2){if(ppgBatch.active())batchAbort(ppgbatch::Fault::Cancelled);else if(!ppgBatchLease)ppgBatch.dismiss();dirty=true;return false;}
 if(nav.state().page==mite::Page::Health&&ppgBatch.visible())return true; // no health settings changes in diagnostic view
 return false;
}
bool batchCommand(const char*b){
 if(strncmp(b,"PPG BATCH ",10))return false;
 if(!strcmp(b,"PPG BATCH STATUS")){Serial.printf("PPGBATCH state=%u fault=%u rounds=%u saved=%u wired=%d storage_busy=%d storage_lock=%d\n",unsigned(ppgBatch.phase()),unsigned(ppgBatch.fault()),unsigned(ppgBatch.round()),unsigned(ppgBatch.saved()),ppgBatch.wired(),ppgBatchStorage.busy(),ppgBatchStorage.locked());return true;}
 if(!strcmp(b,"PPG BATCH STOP")){batchAbort(ppgbatch::Fault::Cancelled);Serial.println("PPGBATCH STOP");return true;}
 const bool wired=!strcmp(b,"PPG BATCH ARM USB");
 if(wired||!strcmp(b,"PPG BATCH ARM")){
  if(!ppgBatchStorage.pending()&&!ppgBatchStorage.quarantined()&&!ppgBatchLease&&healthRuntime.capture().state()==ppgcap::State::Off&&!healthRuntime.awakeRequired()&&batchCommon()&&sleep.timeValid()&&ppgBatch.arm(millis(),sleep.usbConnected(),true,wired)){
   ppgBatchReadyShown=false;ppgBatchFatalAfterSave=false;ppgBatchId=esp_random();if(!ppgBatchId)ppgBatchId=1;dirty=true;Serial.println(wired?"PPGBATCH ARMED USB: open Health, physical Start within 120s":"PPGBATCH ARMED: unplug, wait safe battery, open Health, physical Start within 120s");
  }else Serial.println("PPGBATCH ARM REJECTED");return true;
 }
 Serial.println("PPGBATCH REJECTED");return true;
}
