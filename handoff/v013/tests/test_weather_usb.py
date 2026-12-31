#!/usr/bin/env python3
"""Prove the retired utility fails closed without importing network/serial code."""
import importlib.util,subprocess,sys,unittest
from pathlib import Path
p=Path(__file__).resolve().parent.parent/'tools/watchy_weather_usb.py'
spec=importlib.util.spec_from_file_location('retired_weather',p);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
class RetiredWeatherTests(unittest.TestCase):
 def test_every_entry_disabled(self):
  for f in (m.fetch,m.push,m.deliver):
   with self.assertRaisesRegex(RuntimeError,'retired'): f('COM4',None)
 def test_cli_no_retry(self):
  r=subprocess.run([sys.executable,str(p),'COM4'],capture_output=True,text=True);self.assertNotEqual(r.returncode,0);self.assertIn('retired',r.stderr);self.assertNotIn('WEATHER OK',r.stdout)
if __name__=='__main__':unittest.main()
