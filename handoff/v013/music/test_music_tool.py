import tempfile, unittest, wave
from pathlib import Path
import watchy_music as m
class MusicTool(unittest.TestCase):
    def test_playlist_roundtrip(self):
        with tempfile.TemporaryDirectory() as td:
            r=Path(td);p=r/'watchy_music'/'01'
            m.main([td,'create','1']); self.assertFalse(p.exists())
            m.main([td,'create','1','--apply']);self.assertTrue(p.is_dir())
            self.assertEqual(m.playlist_name(p),'01')
            m.rename(p,'测试歌单');self.assertFalse((p/'name.txt').exists())
            m.rename(p,'测试歌单',True);self.assertEqual(m.playlist_name(p),'测试歌单')
            a=r/'silence.wav'
            with wave.open(str(a),'wb') as f:f.setparams((1,2,44100,0,'NONE',''));f.writeframes(bytes(882))
            m.add(p,a);self.assertFalse((p/a.name).exists())
            m.add(p,a,True);self.assertEqual((p/a.name).read_bytes(),a.read_bytes())
            with self.assertRaises(ValueError):m.add(p,a,True)
    def test_crc_recovery_and_usb_dry_run(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/'01';p.mkdir()
            m.rename(p,'First',True)
            (p/'name.02.txt').write_bytes(b'00000000\nbroken')
            self.assertEqual(m.playlist_name(p),'First')
            m.rename(p,'Third',True)
            self.assertEqual(m.playlist_name(p),'Third')
            self.assertTrue((p/'name.02.txt').exists())
            m.rename_usb('COM4',1,'新歌单',False) # never opens hardware
            with self.assertRaises(ValueError):m.rename_usb('COM4',1,'bad\n',False)
    def test_paths(self):
        self.assertFalse(m.track_ok('../sound.wav'));self.assertTrue(m.track_ok('x.mp3'));self.assertFalse(m.track_ok('.x.wav'))
        self.assertFalse(m.name_ok('x\n'));self.assertFalse(m.name_ok('字'*16));self.assertTrue(m.name_ok('短名'))
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(ValueError):m.selected(Path(d),0)
    def test_shared_roundtrip(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);p=root/'Playlists'/'01.m3u8'
            m.main([d,'shared-create','1']);self.assertFalse(p.exists())
            m.main([d,'shared-create','1','--apply']);self.assertEqual(p.read_bytes(),b'#EXTM3U\n')
            p.write_bytes(b'#EXTM3U\n../Music/a.mp3\n../Music/a.mp3\n')
            m.main([d,'shared-rename','1','test','--apply']);self.assertFalse(p.exists());self.assertEqual((p.parent/'test.m3u8').read_bytes(),b'#EXTM3U\n../Music/a.mp3\n../Music/a.mp3\n')
            m.main([d,'shared-create','1','--apply'])
            with self.assertRaises(ValueError):m.main([d,'shared-rename','1','test','--apply'])
            with self.assertRaises(ValueError):m.main([d,'shared-rename','1','../escape','--apply'])
    def test_bad_wave(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'fake.wav';p.write_bytes(b'not wave');self.assertFalse(m.wav_ok(p))
if __name__=='__main__':unittest.main()
