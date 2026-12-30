import argparse
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from importlib.util import find_spec
from pathlib import Path
ROOT=Path(__file__).resolve().parent
NAME="PUKEY_GODDESS_SHOT_TRICK"
def game_archives(game):
 paks=game/NAME/"Content/Paks"
 for ext in ("pak","utoc","ucas"):
  archive=paks/ f"{NAME}-Windows.{ext}"
  if not archive.is_file():
   raise ValueError(f"Missing {archive.name}. Select the folder containing {NAME}.exe.")
 return paks
def run(*args,cwd):
 print(">",shlex.join(map(str,args)),flush=True)
 subprocess.run(args,cwd=cwd,check=True)
def convert_assets(game,paks,stage):
 raw=stage/"game_asset_library/raw"
 print("@15 Unpacking the game",flush=True)
 run("repak","unpack",paks/(NAME+"-Windows.pak"),"-o",raw/"pak","-q",cwd=stage)
 run("retoc","to-legacy",paks,raw/"iostore","--no-shaders",cwd=stage)
 tools=(
  (22,"extract_assets","Preparing menu artwork"),
  (25,"import_game","Importing audio, text and movies"),
  (48,"bake_tavern","Building the tavern"),
  (53,"battle_assets","Preparing the showdown"),
  (56,"showdown_hud","Converting the HUD"),
  (59,"showdown_motion","Converting animations"),
  (68,"level_one","Preparing Level 1"),
  (72,"approach","Preparing dialogue choices"),
  (74,"soul","Converting souls"),
  (78,"key_scenes","Converting key scenes"),
  (81,"seated_view","Rendering the seated view"),
  (83,"title_entry","Converting the opening"),
  (85,"pause_menu","Preparing the pause menu"),
  (87,"player_level","Preparing the XP display"),
  (89,"return_audio","Converting sound effects"),
  (91,"waves","Preparing screen effects"),
 )
 for percent,tool,label in tools:
  print(f"@{percent} {label}",flush=True)
  args=["--game",game] if tool=="extract_assets" else [stage/"export"]
  run(sys.executable,"tools/"+tool+".py",*args,cwd=stage)
def build(game,paks,stage,target):
 for folder in ("assets","romfs","build","docs","game_asset_library/raw"):
  (stage/folder).mkdir(parents=True,exist_ok=True)
 for folder in ("tools","source"):
  shutil.copytree(
   ROOT/folder,
   stage/folder,
   dirs_exist_ok=True,
   ignore=shutil.ignore_patterns("__pycache__"),
  )
 shutil.copy(ROOT/"Makefile",stage)
 converted=stage/"converted"
 if not converted.exists():
  convert_assets(game,paks,stage)
  converted.touch()
 print("@93 Compiling and packaging",flush=True)
 run("make","-s",target,cwd=stage)
def check_tools(target,download):
 sdk=Path(os.environ.setdefault("DEVKITPRO","/opt/devkitpro"))
 os.environ.setdefault("DEVKITARM",str(sdk/"devkitARM"))
 os.environ["PATH"]=str(sdk/"tools/bin")+os.pathsep+os.environ["PATH"]
 if download:
  from tools.dependencies import setup
  setup()
 needed=["repak","retoc","ffmpeg","vgmstream-cli","make","tex3ds","smdhtool","picasso"]
 needed.extend(["makerom","bannertool"] if target=="cia" else ["3dsxtool"])
 missing=[name for name in needed if not shutil.which(name)]
 if missing:
  raise ValueError("Install these tools on PATH: "+", ".join(missing))
 if not (sdk/"libctru/include/citro2d.h").exists():
  raise ValueError("Install devkitPro 3ds-dev and set DEVKITPRO")
 if not find_spec("numpy") or not find_spec("PIL"):
  raise ValueError("Install Pillow and NumPy: python3 -m pip install Pillow numpy")
def prepare_workspace(stage,game,paks):
 marker=stage/".dsflux"
 archives=[]
 for path in sorted(paks.iterdir()):
  info=path.stat()
  archives.append((path.name,info.st_size,info.st_mtime_ns))
 identity= f"dsflux-v087\n{game}\n{archives}"
 stage.mkdir(parents=True,exist_ok=True)
 if any(stage.iterdir()) and (not marker.is_file() or marker.read_text()!=identity):
  raise ValueError("Choose an empty --work directory for this installation.")
 marker.write_text(identity)
def main():
 parser=argparse.ArgumentParser(description="Build dsflux v087 from your Steam installation")
 parser.add_argument(
  "game",
  type=Path,
  nargs="?",
  default=Path.home()/".local/share/Steam/steamapps/common"/NAME,
 )
 parser.add_argument("-o","--output",type=Path,default=Path("dsflux-v087.cia"))
 parser.add_argument(
  "--work",type=Path,help="Keep a dedicated conversion directory for repeat builds"
 )
 parser.add_argument(
  "--get-tools",action="store_true",help="Fetch pinned Linux extraction and packaging tools"
 )
 args=parser.parse_args()
 game=args.game.expanduser().resolve()
 output=args.output.expanduser().resolve()
 extension=output.suffix.lower()
 if extension not in (".cia",".3dsx"):
  parser.error("Choose a .cia or .3dsx output file.")
 target="cia" if extension==".cia" else "release"
 if output.exists():
  parser.error(f"{output} already exists. Choose another filename with -o.")
 try:
  paks=game_archives(game)
  check_tools(target,args.get_tools)
 except ValueError as error:
  parser.error(str(error))
 with tempfile.TemporaryDirectory() as tmp:
  stage=args.work.expanduser().resolve() if args.work else Path(tmp)
  if stage==output or stage in output.parents:
   parser.error("Choose an output outside the working directory.")
  if args.work:
   try:
    prepare_workspace(stage,game,paks)
   except ValueError as error:
    parser.error(str(error))
  build(game,paks,stage,target)
  print("@98 Writing output",flush=True)
  output.parent.mkdir(parents=True,exist_ok=True)
  product=stage/"build"/("dsflux"+extension)
  with product.open("rb") as src,output.open("xb") as dest:
   try:
    shutil.copyfileobj(src,dest)
    dest.flush()
   except OSError:
    output.unlink(missing_ok=True)
    raise
 print("Built",output)
if __name__=="__main__":
 try:
  main()
 except subprocess.CalledProcessError as error:
  raise SystemExit(f"Build failed: {error.cmd[0]} exited with code {error.returncode}.")
 except OSError as error:
  raise SystemExit(str(error))
