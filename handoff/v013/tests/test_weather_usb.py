from pathlib import Path
import importlib.util, unittest
from types import SimpleNamespace
p=Path(__file__).parent.parent/'tools/watchy_weather_usb.py'
sp=importlib.util.spec_from_file_location('weather',p);m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
STAMP=1760000000
class Clock:
 def __init__(self):self.t=0.
 def monotonic(self):return self.t
 def pause(self,dt):self.t+=dt

def status(epoch=STAMP,panel=1,busy=0,fault=0,pattern=0,frame='1/1',usb=1,awake=0,shutdown=0,running=0,stop=0,worker=0,ack=1,sensors=True,valid=True):
 if not valid:epoch=0
 return (f'Zhiyu v013 staged app=10000 cap=3145728 flash=16777216 psram=0 epoch={epoch} panel={panel} busy={busy} fault={fault} pattern={pattern} frame={frame}\r\n'
         f'sleep=0 valid={int(valid)} epoch={epoch} time_source={"rtc-deep" if valid else "none"} blocked=usb host_pref_eligible=0 pref=0 pref_known=1 usb_host={usb} fault=none\r\n'
         f'weather_known=0 weather_sky=0 weather_celsius=0 weather_busy={worker}\r\n'+
         (f'PPG phase=0 progress=0 fault=0 awake={awake} shutdown_required={shutdown}\r\nSTEP scope=observed-not-all-day mode=0 running={running} valid=0 count=0 stop_unverified={stop}\r\n' if sensors else '')+
         f'D67 trace mode=full ack={ack} reason=none\r\n')

class Port:
 def __init__(self,clock,replies,answer=b'WEATHER OK\n'):
  self.clock=clock;self.replies=list(replies);self.answer=answer;self.buf=bytearray();self.commands=[];self.events=[];self._dtr=True;self._rts=True;self.port=None
 @property
 def in_waiting(self):return len(self.buf)
 def read(self,n):
  out=bytes(self.buf[:n]);del self.buf[:n];return out
 def write(self,b):
  self.commands.append(b)
  if b==b'STATUS\n':
   r=self.replies.pop(0) if len(self.replies)>1 else self.replies[0] if self.replies else ''
   self.buf.extend(r.encode())
  else:
   assert b==b'WEATHER 1760000000 3 -12\n',b
   self.buf.extend(self.answer)
  return len(b)
 def readline(self,n):
  if not self.buf:self.clock.pause(.2);return b''
  try:k=self.buf.index(10)+1
  except ValueError:k=len(self.buf)
  return self.read(min(k,n))
 @property
 def dtr(self):return self._dtr
 @dtr.setter
 def dtr(self,v):self.events.append(('dtr',v));self._dtr=v
 @property
 def rts(self):return self._rts
 @rts.setter
 def rts(self,v):self.events.append(('rts',v));self._rts=v
 def open(self):self.events.append(('open',self.port));assert not self.dtr and not self.rts
 def close(self):self.events.append(('close',None))
 def __enter__(self):return self
 def __exit__(self,*args):self.close()

class WeatherUSBTests(unittest.TestCase):
 def test_mapping(self):
  for code,t,sky in [(113,-90,1),(143,0,2),(248,60,2),(260,-1,2),(395,-12,3)]:self.assertEqual(m.decode({'current_condition':[{'temp_C':str(t),'weatherCode':str(code)}]}),(sky,t))
  for t,c in [('61','113'),('-91','113'),('x','113'),('0','396'),(0,'113')]:
   with self.assertRaises(ValueError):m.decode({'current_condition':[{'temp_C':t,'weatherCode':c}]})
 def setup(self,replies,answer=b'WEATHER OK\n'):
  c=Clock();p=Port(c,replies,answer)
  def ctor(**kw):
   self.assertEqual(kw['port'],None);self.assertFalse(kw['dsrdtr']);self.assertFalse(kw['rtscts']);return p
  return c,p,SimpleNamespace(Serial=ctor)
 def deliver(self,c,p,serial,weather_only=False,ports=None):
  ports=ports or (lambda:[SimpleNamespace(device='COM4',vid=0x303A,pid=0x1001)])
  return m.deliver('COM4',(STAMP,3,-12),ports,serial,c.monotonic,c.pause,weather_only)
 def test_modem_before_open_timestamp_wait_and_one_ack(self):
  c,p,s=self.setup([status(STAMP-1),status(STAMP,busy=1),status()]);self.deliver(c,p,s)
  self.assertEqual(p.events[:3],[('dtr',False),('rts',False),('open','COM4')]);self.assertEqual(p.events[-1],('close',None))
  self.assertEqual(p.commands,[b'STATUS\n']*3+[b'WEATHER 1760000000 3 -12\n'])
 def test_reset_invalid_no_writes_and_rerun_after_separate_sync(self):
  c,p,s=self.setup([status(valid=False)]);
  with self.assertRaisesRegex(m.sync.ProtocolError,'invalid/reset'):self.deliver(c,p,s)
  self.assertTrue(p.commands and all(x==b'STATUS\n' for x in p.commands));self.assertLess(c.t,7.5)
  c,p,s=self.setup([status()]);self.deliver(c,p,s);self.assertEqual(p.commands[-1],b'WEATHER 1760000000 3 -12\n')
 def test_stale_and_future_reject(self):
  for epoch in (STAMP+11,STAMP-20):
   c,p,s=self.setup([status(epoch)])
   with self.assertRaises(m.sync.ProtocolError):self.deliver(c,p,s)
   self.assertTrue(all(x==b'STATUS\n' for x in p.commands));self.assertLess(c.t,7.5)
 def test_fault_and_unready_owner_no_weather(self):
  for kw in ({'panel':0},{'busy':1},{'fault':1},{'pattern':1},{'frame':'1/2'},{'ack':0},{'usb':0},{'awake':1},{'shutdown':1},{'running':1},{'stop':1},{'worker':1},{'sensors':False}):
   c,p,s=self.setup([status(**kw)])
   with self.assertRaises(m.sync.ProtocolError):self.deliver(c,p,s)
   self.assertTrue(all(x==b'STATUS\n' for x in p.commands),kw)
  c,p,s=self.setup([status(sensors=False)]);self.deliver(c,p,s,weather_only=True)
  c,p,s=self.setup([status(awake=1)]);
  with self.assertRaises(m.sync.ProtocolError):self.deliver(c,p,s,weather_only=True)
 def test_wrong_port_identity_no_open(self):
  c,p,s=self.setup([status()]);
  with self.assertRaises(m.sync.IdentityError):self.deliver(c,p,s,ports=lambda:[SimpleNamespace(device='COM4',vid=0,pid=0)])
  self.assertFalse(p.events or p.commands)
  c,p,s=self.setup([status().replace('app=10000','app=210000')]);
  with self.assertRaises(m.sync.IdentityError):self.deliver(c,p,s)
  self.assertEqual(p.commands,[b'STATUS\n'])
 def test_rejected_or_lost_ack_never_retry(self):
  for answer,exception in ((b'WEATHER REJECTED\n',m.sync.ProtocolError),(b'',TimeoutError),(b'Zhiyu v013 staged app=10000\n',m.sync.ProtocolError)):
   c,p,s=self.setup([status()],answer)
   with self.assertRaises(exception):self.deliver(c,p,s)
   self.assertEqual(p.commands.count(b'WEATHER 1760000000 3 -12\n'),1)
 def test_partial_or_malformed_status(self):
  for r in (status().replace('D67 trace mode=full ack=1 reason=none\r\n',''),status().replace('usb_host=1','usb_host=oops'),status().replace('frame=1/1','frame=x')):
   c,p,s=self.setup([r]);
   with self.assertRaises(m.sync.ProtocolError):self.deliver(c,p,s)
   self.assertTrue(all(x==b'STATUS\n' for x in p.commands))
if __name__=='__main__':unittest.main()
