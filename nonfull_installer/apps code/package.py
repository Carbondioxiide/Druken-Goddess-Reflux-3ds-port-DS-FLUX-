import hashlib
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path
from zipfile import ZIP_DEFLATED,ZipFile
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
OUT=ROOT.parent/"build/versions/v087-desktop-09"
def sources():
 for folder in ("installer","desktop"):
  for path in sorted((ROOT/folder).rglob("*")):
   if (
    path.is_file()
    and "__pycache__" not in path.parts
    and ".ruff_cache" not in path.parts
   ):
    yield path
def runtime(name,path,digest):
 with path.open("rb") as stream:
  if hashlib.file_digest(stream,"sha256").hexdigest()!=digest:
   raise SystemExit(f"Unexpected {name} runtime")
 target=ROOT/"runtime"/name
 if not target.exists():
  with tarfile.open(path) as archive:
   archive.extractall(target,filter="data")
 return target/"python"
def main():
 linux,windows=[Path(arg).resolve() for arg in sys.argv[1:]]
 python=runtime(
  "linux",linux,"482ab7e324d42b0701f9ae88a8a86e9591b84a9a89d69e91d760796474609aad"
 )
 runtime("win",windows,"51ce1061f62891598a63d3adefd55d4e6381ac82f2d2dbc7fe352511789831da")
 OUT.mkdir(parents=True,exist_ok=True)
 with ZipFile(OUT/"dsflux-v087-source.zip","w",ZIP_DEFLATED) as archive:
  for path in sources():
   archive.write(path,path.relative_to(ROOT))
 launcher=OUT/"dsflux-v087-linux.run"
 with launcher.open("wb") as stream:
  stream.write((HERE/"linux.sh").read_bytes().rstrip()+b"\n")
  with tarfile.open(fileobj=stream,mode="w:gz",compresslevel=4) as archive:
   archive.add(python,"python",filter=lambda m: None if "__pycache__" in m.name else m)
   for path in sources():
    if path.is_relative_to(ROOT/"installer"):
     archive.add(path,path.relative_to(ROOT))
 launcher.chmod(0o755)
 subprocess.run(
  [
   "makensis",
   "-V2",
   f"-DLINUX={linux}",
   f"-DOUTPUT={OUT / 'dsflux-v087.exe'}",
   "windows.nsi",
  ],
  cwd=HERE,
  check=True,
 )
 shutil.copyfile(ROOT/"installer/INSTALL.md",OUT/"INSTALL.md")
if __name__=="__main__":
 main()
