import sys,unittest,struct,zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from battrend_analyze import parse,analyze,MAGIC,COMMIT

def slot(kind,seq,payload):
 p=bytearray(64);struct.pack_into('<II',p,0,MAGIC,seq);p[8]=kind;p[9]=len(payload);p[12:12+len(payload)]=payload;c=zlib.crc32(p[:52]);struct.pack_into('<III',p,52,c,~c&0xffffffff,COMMIT);return bytes(p)
def row(n,t,raw,mv,flags):
 p=bytearray(40);struct.pack_into('<II7H',p,0,1800000000+t,t,n,raw,raw,raw,mv,mv,mv);p[22]=flags;p[23]=1;p[37]=1 if raw==4095 else 0;return p
class Trend(unittest.TestCase):
 def test_saturated_and_torn(self):
  b=slot(1,1,struct.pack('<6I',1800000000,1,900,16,42,43))+slot(2,2,row(1,20,4095,3134,6))+slot(2,3,row(2,80,4095,3134,6))+slot(2,4,row(3,140,3210,2800,3))+slot(2,5,row(4,200,3200,2790,3));m,rows,e,st=parse(b+b'bad');self.assertEqual(st,'torn-tail');a=analyze(rows,m);self.assertEqual(a['high_saturated_count'],2);self.assertEqual(a['sampled_saturated_span_s'],60);self.assertEqual(a['first_unsaturated_after_saturation_s'],140);self.assertEqual(a['valid_fraction'],0.5);self.assertEqual(a['adc_mv_change_per_h'],-600);self.assertIsNone(a['calibrated_cell_mv_change_per_h']);self.assertEqual(parse(b+slot(3,6,struct.pack('<II',1800000300,6)))[3],'closed')
 def test_valid_crc_invalid_interval(self):
  b=slot(1,1,struct.pack('<6I',1800000000,1,900,16,42,43))+slot(2,2,row(1,20,4095,3134,6))+slot(2,3,row(2,21,4095,3134,6))+slot(3,4,struct.pack('<II',1800000030,6));m,rows,e,st=parse(b);self.assertEqual(st,'invalid-interval');self.assertEqual(len(rows),1);self.assertIsNone(e)
if __name__=='__main__':unittest.main()

