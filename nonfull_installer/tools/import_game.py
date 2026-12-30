import csv
import json
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from battle_assets import ROOT,english,game,image
from PIL import Image
from showdown_motion import pak,tiled
recipes=json.loads(Path(__file__).with_name("recipes.json").read_text())
assets=ROOT/"assets"
ds=ROOT/"export"
audio=ds/"assets/audio/Bacchus/Audio"
textures=ds/"assets/textures/Bacchus"
def decode(source,dest):
 with tempfile.TemporaryDirectory() as tmp:
  track=Path(tmp)/"track.ueba"
  wav=track.with_suffix(".wav")
  data=source.read_bytes()
  start=data.index(b"ABEU")
  track.write_bytes(data[start:start+28]+source.with_suffix(".ubulk").read_bytes())
  subprocess.run(
   ["vgmstream-cli","-i","-o",wav,track],stdout=subprocess.DEVNULL,check=True
  )
  options=(
   ["-af","volume=0.36"]
   if source.parent.name=="BGM" and source.stem!="bgm010"
   else []
  )
  if dest.suffix==".ogg":
   options+=["-c:a","libvorbis","-q:a","4"]
  else:
   options+=["-ar","32000","-ac","1","-f","s16le"]
  subprocess.run(["ffmpeg","-v","error","-y","-i",wav,*options,dest],check=True)
def audio_assets():
 paths={}
 for folder in ("BGM","ME","SE","Voice"):
  paths.update((p.stem,p) for p in (game/"Audio"/folder).glob("*.uexp"))
 cues=[
  f"BATTLE_{group}_PHASE000_0{i}0"
  for group in ("BOTTLE","B-CHOICE","CHEERS")
  for i in range(6 if group=="B-CHOICE" else 5)
 ]
 def convert(name):
  src=paths[name]
  if (
   name in cues
   or name.startswith(("SYS_","EVE_050","BAR_F_START000"))
   or src.parent.name in ("SE","ME")
  ):
   dest=audio/src.parent.name/(name+".ogg")
   dest.parent.mkdir(parents=True,exist_ok=True)
   decode(src,dest)
  if name not in cues:
   decode(src,assets/("story_"+name+".pcm"))
 with ThreadPoolExecutor(max_workers=4) as pool:
  list(pool.map(convert,recipes["audio"]+cues))
 decode(paths["bgm010"],assets/"menu_music.pcm")
 subprocess.run(
  [
   "ffmpeg",
   "-v",
   "error",
   "-y",
   "-i",
   pak/"Movie/Logo/T_PRERENDER_OP_EN.mp4",
   "-vn",
   "-ar",
   "32000",
   "-ac",
   "1",
   "-f",
   "s16le",
   assets/"intro_audio.pcm",
  ],
  check=True,
 )
def graphics():
 for name in (
  "line_0316",
  "daialgue_0316",
  "EXPbar_Negative",
  "EXPbar_Positive",
  "Base_Button_Normal_",
  "Base_Button_Hovered_",
  "HELP_ICON",
  "DialogueBox_Obi_White",
  "FRAME_HEADING_NORMAL",
  "T_KEY_I_00_SilverKey",
  "T_KEY_I_01_GoldKey",
  "T_DrunkPostProcessMask",
  "bb3894f3e9c831c2",
 ):
  if name in ("line_0316","daialgue_0316"):
   src=game/"Art/UI/GameOver"/(name+".uexp")
  else:
   src=next(game.rglob(name+".uexp"))
  dest=textures/src.relative_to(game).with_suffix(".png")
  dest.parent.mkdir(parents=True,exist_ok=True)
  image(str(src.relative_to(game).with_suffix(""))).save(dest)
 message=image("Bacchus_GUI_28_MessageObi").crop((0,461,1920,614))
 message.resize((400,32),Image.Resampling.LANCZOS).save(assets/"message.png")
 image("T_MainGame_RunSkillFrame").resize((400,225),Image.Resampling.LANCZOS).save(
  assets/"skill_frame.png"
 )
 with (assets/"powers.bin").open("wb") as out:
  for name in recipes["frames"]:
   frame=image(name)
   if name.startswith("T_FAM") and frame.width>frame.height:
    x=(frame.width-frame.height)//2
    frame=frame.crop((x,0,x+frame.height,frame.height))
   out.write(tiled(frame.resize((256,256),Image.Resampling.LANCZOS)))
def render_template(template,phrases):
 return re.sub(r"@([^@]+)@", lambda match:phrases[match[1]],template)
def import_game():
 from search_media import opening,write_bar
 (ds/"catalog/localization").mkdir(parents=True,exist_ok=True)
 (ds/"source/project_from_pak").mkdir(parents=True,exist_ok=True)
 content=ds/"source/project_from_pak/Content"
 if not content.exists():
  content.symlink_to(pak.parent,target_is_directory=True)
 with (ds/"catalog/localization/text_en.tsv").open("w",newline="") as f:
  rows=csv.writer(f,delimiter="\t")
  for table in ("System","UI","Bar_Femme","Battle","Event"):
   for k,v in english(table).items():
    rows.writerow([table,k,v])
 for name,tables in [("bar",["BarTalk"]),("powers",["Battle","Trick","FamRule"])]:
  phrases={}
  for table in tables:
   for key,text in english(table).items():
    if name=="bar":
     text=" ".join(text.split())
    else:
     text=text.replace("’","'").replace("…","...").replace("—","-")
    phrases[key]=json.dumps(text)
  template=(ROOT/ f"tools/{name}.in").read_text()
  (ROOT/ f"source/{name}.h").write_text(render_template(template,phrases))
 graphics()
 audio_assets()
 opening()
 with (assets/"bar.bin").open("wb") as stream:
  write_bar(stream)
if __name__=="__main__":
 import_game()
