from pathlib import Path
import importlib.util
p=Path(__file__).parent.parent/'tools/watchy_weather_usb.py'
sp=importlib.util.spec_from_file_location("weather",p);m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
for code,t,sky in [(113,-90,1),(143,0,2),(248,60,2),(260,-1,2),(395,-12,3)]:
 assert m.decode({'current_condition':[{'temp_C':str(t),'weatherCode':str(code)}]})==(sky,t)
for t,c in [('61','113'),('-91','113'),('x','113'),('0','396'),(0,'113')]:
 try:m.decode({'current_condition':[{'temp_C':t,'weatherCode':c}]});assert False
 except ValueError:pass
class Serial:
 def __init__(self,answer):self.answer=answer
 def reset_input_buffer(self):pass
 def write(self,b):assert b==b"WEATHER 1760000000 3 -12\n"
 def flush(self):pass
 def readline(self):return self.answer
assert m.push(Serial(b"WEATHER OK\n"),1760000000,3,-12)
assert not m.push(Serial(b"WEATHER REJECTED\n"),1760000000,3,-12)
print("PASS PC weather mapping and exact serial acknowledged push/reject.")
