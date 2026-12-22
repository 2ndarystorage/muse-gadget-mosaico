#!/usr/bin/env python3
"""Build the public Mac ZIP from an explicit source tree, without local state."""
from pathlib import Path
import hashlib,stat,zipfile
ROOT=Path(__file__).resolve().parents[1]
NAME='Mosaico-USB-Setup-Mac-v1.0.1'
SOURCE=ROOT/'mac-usb-setup'
def build(destination=None):
 out=Path(destination) if destination else ROOT/'downloads'/(NAME+'.zip')
 out.parent.mkdir(parents=True,exist_ok=True)
 with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
  for p in sorted(SOURCE.rglob('*')):
   if not p.is_file() or '__pycache__' in p.parts or p.name.startswith(('.', '._')) or p.suffix in ('.pyc','.pyo'):continue
   if p.suffix not in ('.py','.html','.md','.txt','.command') and p.name!='LICENSE':raise ValueError('Unexpected distribution file: '+str(p))
   info=zipfile.ZipInfo(NAME+'/'+p.relative_to(SOURCE).as_posix(),date_time=(2026,1,1,0,0,0))
   info.create_system=3;info.external_attr=(stat.S_IFREG | (0o755 if p.suffix=='.command' else 0o644))<<16
   info.compress_type=zipfile.ZIP_DEFLATED
   archive.writestr(info,p.read_bytes())
 digest=hashlib.sha256(out.read_bytes()).hexdigest()
 out.with_suffix(out.suffix+'.sha256').write_text(digest+'  '+out.name+'\n')
 print(out.name, out.stat().st_size,'bytes',digest)
 return out
if __name__=='__main__':build()
