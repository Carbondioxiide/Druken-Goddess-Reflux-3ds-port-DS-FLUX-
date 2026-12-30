import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path
from tools.dependencies import download
CACHE=Path.home()/".cache/dsflux"
SDK_LAYER="3c5026e520aeec9e208399f6d0a62098d5ee4c13d8cca97cdb9adbc6bb56a1c0"
MAKE_HASH="a1a83af8cbd854af887b72ad196b1f4af58387815e21ced1000253a116a46e2a"
def verify(path,digest):
 with path.open("rb") as f:
  if hashlib.file_digest(f,"sha256").hexdigest()!=digest:
   raise SystemExit(f"Download verification failed: {path.name}")
def sdk():
 root=CACHE/SDK_LAYER[:12]
 if not root.exists():
  print("> Download devkitARM and libctru (215 MB)",flush=True)
  url="https://auth.docker.io/token?service=registry.docker.io&scope=repository:devkitpro/devkitarm:pull"
  with tempfile.TemporaryDirectory(dir=CACHE) as folder:
   auth=Path(folder)/"registry.json"
   download(url,auth)
   token=json.loads(auth.read_text())["token"]
   path=Path(folder)/"devkitarm.tar.gz"
   download(
    "https://registry-1.docker.io/v2/devkitpro/devkitarm/blobs/sha256:"+SDK_LAYER,
    path,
    {"Authorization":"Bearer "+token},
   )
   verify(path,SDK_LAYER)
   prefixes=tuple(
    "opt/devkitpro/"+d for d in ("devkitARM/","libctru/","tools/","portlibs/3ds/")
   )
   with tarfile.open(path) as archive:
    files=[entry for entry in archive if entry.name.startswith(prefixes)]
    archive.extractall(folder,files,filter="data")
   (Path(folder)/"opt/devkitpro").rename(root)
 os.environ["DEVKITPRO"]=str(root)
 os.environ["DEVKITARM"]=str(root/"devkitARM")
def make(bin_dir):
 if shutil.which("make"):
  return
 print("> Download GNU Make",flush=True)
 with tempfile.TemporaryDirectory(dir=CACHE) as folder:
  path=Path(folder)/"make.deb"
  download("https://deb.debian.org/debian/pool/main/m/make-dfsg/make_4.3-4.1_amd64.deb",path)
  verify(path,MAKE_HASH)
  with path.open("rb") as deb:
   deb.seek(8)
   while header:=deb.read(60):
    length=int(header[48:58])
    data=deb.read(length+length%2)
    if header.startswith(b"data.tar"):
     with tarfile.open(fileobj=io.BytesIO(data)) as archive:
      exe=Path(folder)/"make"
      exe.write_bytes(archive.extractfile("./usr/bin/make").read())
      exe.chmod(0o755)
      exe.replace(bin_dir/"make")
     return
  raise SystemExit("GNU Make missing from package")
def packages(bin_dir):
 target=CACHE/"packages-v1"
 if not target.exists():
  with tempfile.TemporaryDirectory(dir=CACHE) as folder:
   libs=Path(folder)/"libs"
   requirements=["Pillow==11.3.0","numpy==2.3.5","imageio-ffmpeg==0.6.0"]
   print("> pip install",*requirements,flush=True)
   subprocess.run(
    [
     sys.executable,
     "-m",
     "pip",
     "--isolated",
     "install",
     "--no-cache-dir",
     "--disable-pip-version-check",
     "--only-binary=:all:",
     "--target",
     libs,
     *requirements,
    ],
    check=True,
   )
   libs.rename(target)
 os.environ["PYTHONPATH"]=str(target)
 ffmpeg=bin_dir/"ffmpeg"
 if not ffmpeg.exists():
  ffmpeg.symlink_to(next((target/"imageio_ffmpeg/binaries").glob("ffmpeg-linux*")))
def main():
 bin_dir=CACHE/"bin"
 bin_dir.mkdir(parents=True,exist_ok=True)
 os.environ["PATH"]=os.pathsep.join(
  [str(bin_dir),str(Path(sys.executable).parent),os.environ["PATH"]]
 )
 os.environ["TMPDIR"]=str(CACHE)
 print("@2 Setting up Python and FFmpeg",flush=True)
 packages(bin_dir)
 print("@6 Setting up the 3DS compiler",flush=True)
 sdk()
 make(bin_dir)
 print("@11 Checking conversion tools",flush=True)
 script=Path(__file__).with_name("install.py")
 os.execv(sys.executable,[sys.executable,"-u",str(script),"--get-tools",*sys.argv[1:]])
if __name__=="__main__":
 try:
  main()
 except (OSError,subprocess.CalledProcessError) as error:
  raise SystemExit(f"Setup failed: {error}")
