import hashlib
import os
import platform
import shutil
import tarfile
import tempfile
import time
import urllib.request
import zipfile
from pathlib import Path
releases={
 "repak":(
  "trumank/repak/releases/download/v0.2.3/repak_cli-x86_64-unknown-linux-gnu.tar.xz",
  "fce30661c951ce56fd2507a44a1e03637e3ea06a1b7cc8035bd62c0b37dd9457",
 ),
 "retoc":(
  "trumank/retoc/releases/download/v0.1.5/retoc_cli-x86_64-unknown-linux-gnu.tar.xz",
  "aa649cd8751a212ee946fa9c27f883770a9d67ca8d5f0b0c76ad856f44cf5eab",
 ),
 "vgmstream-cli":(
  "vgmstream/vgmstream/releases/download/r2168/vgmstream-linux.zip",
  "e736da315053bf91796d01eca18b54cbcc2d5b328eecdaf15786e7838251f581",
 ),
 "bannertool":(
  "carstene1ns/3ds-bannertool/releases/download/1.2.3/bannertool-1.2.3-linux.tar.gz",
  "9ee19ace394de8a802dd18f07785a71587f12ded616f435aaaf5a6b3d1ff6c60",
 ),
 "makerom":(
  "3DSGuy/Project_CTR/releases/download/makerom-v0.19.0/makerom-v0.19.0-ubuntu_x86_64.zip",
  "871b7bbdcd066c4820268f1c14cbc463a86b74d56288b81eafa18977b9ea4486",
 ),
 "liboo2corelinux64.so.9":(
  "https://raw.githubusercontent.com/WorkingRobot/OodleUE/main/Engine/Source/Programs/Shared/EpicGames.Oodle/Sdk/2.9.10/linux/lib/liboo2corelinux64.so.9",
  "ed7e98f70be1254a80644efd3ae442ff61f854a2fe9debb0b978b95289884e9c",
 ),
}
def binary(path,name):
 if path.suffix==".zip":
  with zipfile.ZipFile(path) as archive:
   return archive.read(next(n for n in archive.namelist() if Path(n).name==name))
 if path.suffix in (".xz",".gz"):
  with tarfile.open(path) as archive:
   entry=next(e for e in archive if e.isfile() and Path(e.name).name==name)
   return archive.extractfile(entry).read()
 return path.read_bytes()
def download(url,path,headers=None):
 for attempt in range(5):
  try:
   request=urllib.request.Request(url)
   for name,value in (headers or {}).items():
    request.add_unredirected_header(name,value)
   with urllib.request.urlopen(request,timeout=90) as response,path.open("wb") as out:
    shutil.copyfileobj(response,out)
   return
  except OSError as error:
   if attempt==4:
    raise
   print(f"Retrying {path.name}: {error}",flush=True)
   time.sleep(2**attempt)
def setup():
 if platform.system()!="Linux" or platform.machine()!="x86_64":
  raise SystemExit("--get-tools requires x86-64 Linux.")
 cache=Path.home()/".cache/dsflux/bin"
 cache.mkdir(parents=True,exist_ok=True)
 for name,(url,digest) in releases.items():
  target=cache/name
  if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest()==digest:
   continue
  if not url.startswith("https://"):
   url="https://github.com/"+url
  print("Downloading",name,flush=True)
  with tempfile.TemporaryDirectory(dir=cache) as tmp:
   path=Path(tmp)/Path(url).name
   download(url,path)
   payload=binary(path,name)
   if hashlib.sha256(payload).hexdigest()!=digest:
    raise SystemExit(f"Checksum failed: {name}")
   path.write_bytes(payload)
   path.chmod(0o755)
   path.replace(target)
 os.environ["PATH"]=str(cache)+os.pathsep+os.environ["PATH"]
