import ctypes
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]/'components/muse'

class PhotoFilesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build=tempfile.TemporaryDirectory()
        lib=Path(cls.build.name)/'files.dylib'
        subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'muse_photo_files.c'),'-o',str(lib)],check=True)
        cls.lib=ctypes.CDLL(str(lib))
        cls.lib.muse_photo_files_save.argtypes=[ctypes.c_char_p,ctypes.c_char_p,ctypes.c_size_t]
        cls.lib.muse_photo_files_save.restype=ctypes.c_bool
        cls.lib.muse_photo_files_select.argtypes=[ctypes.c_char_p,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.POINTER(ctypes.c_int),ctypes.POINTER(ctypes.c_int)]
        cls.lib.muse_photo_files_select.restype=ctypes.c_bool
        for name in ['muse_photo_files_delete','muse_photo_files_restore']:
            fn=getattr(cls.lib,name);fn.argtypes=[ctypes.c_char_p,ctypes.c_char_p];fn.restype=ctypes.c_bool
    @classmethod
    def tearDownClass(cls): cls.build.cleanup()
    def select(self,d,current='',direction=0):
        name=ctypes.create_string_buffer(48);position=ctypes.c_int();total=ctypes.c_int()
        ok=self.lib.muse_photo_files_select(str(d).encode(),current.encode(),direction,name,ctypes.byref(position),ctypes.byref(total))
        return ok,name.value.decode(),position.value,total.value
    def test_save_preserves_jpeg_and_existing_data(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp);(d/'other.txt').write_text('keep')
            jpeg=b'\xff\xd8test\xff\xd9'
            self.assertTrue(self.lib.muse_photo_files_save(tmp.encode(),jpeg,len(jpeg)))
            first=self.select(d)[1]
            self.assertEqual((d/first).read_bytes(),jpeg)
            self.assertTrue(self.lib.muse_photo_files_save(tmp.encode(),jpeg,len(jpeg)))
            last=self.select(d)[1]
            self.assertGreater(last,first)
            self.assertEqual((d/'other.txt').read_text(),'keep')
            self.assertFalse(list(d.glob('*.tmp')))
            self.assertEqual(self.select(d)[2:],(1,2))
    def test_unbounded_navigation_and_ignore_partial_or_foreign_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp)
            for i in range(700): (d/f'photo-{i:020}.jpg').touch()
            for n in ['photo-00000000000000000701.jpg.tmp','notes.jpg','photo-../../bad.jpg','photo-xxxxxxxxxxxxxxxxxxxx.jpg']:
                if '/' not in n:(d/n).touch()
            ok,newest,pos,total=self.select(d)
            self.assertEqual((ok,pos,total),(True,1,700))
            oldest=f'photo-{0:020}.jpg'
            self.assertEqual(self.select(d,newest,1)[2:],(2,700))
            self.assertEqual(self.select(d,oldest,1)[1],oldest)
            self.assertEqual(self.select(d,newest,-1)[1],newest)
            self.assertEqual(self.select(d,oldest,-1)[2:],(699,700))
    def test_empty_unavailable_and_invalid_capture(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertFalse(self.select(Path(tmp))[0])
            self.assertFalse(self.lib.muse_photo_files_save(tmp.encode(),b'bad',3))
            self.assertEqual(list(Path(tmp).iterdir()),[])
        self.assertFalse(self.select(Path(tmp))[0])
    def test_delete_restore_and_browse_after_last_photo(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp);a='photo-'+f'{1:020}'+'.jpg';b='photo-'+f'{2:020}'+'.jpg'
            (d/a).write_bytes(b'first');(d/b).write_bytes(b'second')
            self.assertTrue(self.lib.muse_photo_files_delete(tmp.encode(),b.encode()))
            self.assertFalse((d/b).exists());self.assertEqual((d/'.trash'/b).read_bytes(),b'second')
            self.assertEqual(self.select(d,b,1),(True,a,1,1))
            self.assertTrue(self.lib.muse_photo_files_delete(tmp.encode(),a.encode()))
            self.assertFalse(self.select(d,a,1)[0])
            self.assertTrue(self.lib.muse_photo_files_restore(tmp.encode(),b.encode()))
            self.assertEqual((d/b).read_bytes(),b'second');self.assertEqual(self.select(d,b,2),(True,b,1,1))
    def test_delete_rejects_foreign_paths_and_never_overwrites(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp);name='photo-'+f'{1:020}'+'.jpg';(d/name).write_bytes(b'original')
            for bad in ['../'+name,'other.txt','',name+'/../x']:
                self.assertFalse(self.lib.muse_photo_files_delete(tmp.encode(),bad.encode()))
            self.assertTrue(self.lib.muse_photo_files_delete(tmp.encode(),name.encode()))
            (d/name).write_bytes(b'new file')
            self.assertFalse(self.lib.muse_photo_files_restore(tmp.encode(),name.encode()))
            self.assertEqual((d/name).read_bytes(),b'new file')
            self.assertEqual((d/'.trash'/name).read_bytes(),b'original')
if __name__=='__main__':unittest.main()
