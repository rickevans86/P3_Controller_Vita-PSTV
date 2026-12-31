"""Maintain previous compatibility download URLs after the successful packaging
test. The canonical packages now use the same uncompressed archive layout."""
from pathlib import Path
import hashlib
import shutil
import zipfile

ROOT=Path(__file__).resolve().parents[1]
out=ROOT/"downloads/compat"
out.mkdir(parents=True,exist_ok=True)
checks=[]
for name,titleid,version in [
    ("P3Compat-ControllerTest-v1.1","PCTE00001","01.13"),
    ("P3Compat-Installer-v1.1","PCIN00001","01.14"),
]:
    src=ROOT/"downloads"/(name+".vpk")
    dst=out/(name+"-compat.vpk")
    with zipfile.ZipFile(src) as z:
        assert z.testzip() is None
        assert all(x.compress_type==zipfile.ZIP_STORED for x in z.infolist())
        assert z.read("eboot.bin").startswith(b"SCE\0")
        sfo=z.read("sce_sys/param.sfo")
        assert titleid.encode() in sfo and version.encode() in sfo
        assert z.read("sce_sys/icon0.png")[24:26]==b"\x08\x03"
    shutil.copyfile(src,dst)
    checks.append(f"{hashlib.sha256(dst.read_bytes()).hexdigest()}  {dst.name}")
(out/"SHA256SUMS.txt").write_text("\n".join(checks)+"\n")
