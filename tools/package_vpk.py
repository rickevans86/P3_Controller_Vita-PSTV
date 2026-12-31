"""Write the VitaShell-confirmed, uncompressed VPK layout."""
import argparse
import struct
import zipfile
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument('sfo',type=Path)
p.add_argument('eboot',type=Path)
p.add_argument('icon',type=Path)
p.add_argument('vpk',type=Path)
a=p.parse_args()
sfo=a.sfo.read_bytes()
eboot=a.eboot.read_bytes()
icon=a.icon.read_bytes()
assert sfo[:4]==b'\0PSF' and eboot[:4]==b'SCE\0'
assert icon[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack_from('>IIBB',icon,16)==(128,128,8,3)
with zipfile.ZipFile(a.vpk,'w',compression=zipfile.ZIP_STORED) as z:
    z.writestr('sce_sys/','')
    z.writestr('sce_sys/param.sfo',sfo)
    z.writestr('eboot.bin',eboot)
    z.writestr('sce_sys/icon0.png',icon)
with zipfile.ZipFile(a.vpk) as z:
    assert z.testzip() is None
    assert z.read('eboot.bin')==eboot
    assert z.read('sce_sys/param.sfo')==sfo
    assert z.read('sce_sys/icon0.png')==icon
print(f'{a.vpk.name}: {a.vpk.stat().st_size} bytes')
