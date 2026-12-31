"""Build installer diagnostic variants without changing either executable.
Uses conventional title IDs, an uncompressed ZIP, and the existing indexed icons.
The new IDs intentionally allow a clean installation alongside an old bubble.
"""
from pathlib import Path
import os
import re
import struct
import subprocess
import tempfile
import zipfile

ROOT=Path(__file__).resolve().parents[1]
VITASDK=Path(os.environ.get("VITASDK", "/usr/local/vitasdk"))
OUTPUT=ROOT/"downloads/compat"
OUTPUT.mkdir(parents=True, exist_ok=True)
APPS=(
    ("P3Compat-Installer-v1.1", "PCIN00001", "P3Compat Installer"),
    ("P3Compat-ControllerTest-v1.1", "PCTE00001", "P3Compat Controller Test"),
)
def parse_sfo(data):
    magic, version, key_offset, value_offset, count = struct.unpack_from("<4sIIII",data)
    assert magic==b"\x00PSF"
    out={}
    for i in range(count):
        k,fmt,n,max_n,v=struct.unpack_from("<HHIII",data,20+16*i)
        key=data[key_offset+k:data.index(b"\x00",key_offset+k)].decode()
        out[key]=data[value_offset+v:value_offset+v+n]
    return out

for stem,titleid,title in APPS:
    assert re.fullmatch(r"[A-Z]{4}[0-9]{5}",titleid)
    with zipfile.ZipFile(ROOT/"downloads"/(stem+".vpk")) as src:
        assert src.testzip() is None
        eboot=src.read("eboot.bin")
        icon=src.read("sce_sys/icon0.png")
    assert eboot[:4]==b"SCE\x00"
    assert icon[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack_from(">IIBB",icon,16)==(128,128,8,3)
    with tempfile.TemporaryDirectory() as tmp:
        sfo=Path(tmp)/"param.sfo"
        subprocess.run([str(VITASDK/"bin/vita-mksfoex"),"-s","TITLE_ID="+titleid,"-s","APP_VER=01.13",title,str(sfo)],check=True)
        metadata=sfo.read_bytes()
    f=parse_sfo(metadata)
    assert f["TITLE_ID"].rstrip(b"\x00").decode()==titleid
    assert f["APP_VER"].rstrip(b"\x00")==b"01.13"
    dst=OUTPUT/(stem+"-compat.vpk")
    with zipfile.ZipFile(dst,"w",compression=zipfile.ZIP_STORED) as vpk:
        vpk.writestr("sce_sys/","")
        vpk.writestr("sce_sys/param.sfo",metadata)
        vpk.writestr("eboot.bin",eboot)
        vpk.writestr("sce_sys/icon0.png",icon)
    with zipfile.ZipFile(dst) as vpk:
        assert vpk.testzip() is None
        assert vpk.read("eboot.bin")==eboot
        assert vpk.read("sce_sys/icon0.png")==icon
        assert vpk.read("sce_sys/param.sfo")==metadata
        assert all(i.compress_type==zipfile.ZIP_STORED for i in vpk.infolist())
    print(f"{dst.name}: {dst.stat().st_size} bytes, {titleid}, package and embedded file checks passed")
