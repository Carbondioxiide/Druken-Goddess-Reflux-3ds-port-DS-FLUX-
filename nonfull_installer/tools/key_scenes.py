import json
import subprocess
import sys
from pathlib import Path
from PIL import Image,ImageOps
from showdown_motion import ROOT,tiled
from showdown_motion import key as remove_green
ds=Path(sys.argv[1])
audio=ds/"assets/audio/Bacchus/Audio"
out=ROOT/"assets"
def pedestal_art():
 atlas=Image.new("RGBA",(256,256))
 for i,name in enumerate(("Silver","Gold")):
  im=Image.open(
   ds/ f"assets/textures/Bacchus/Art/Prop/Key/T_KEY_I_0{i}_{name}Key.png"
  ).convert("RGBA")
  im=im.crop(im.getbbox())
  im.thumbnail((124,252),Image.Resampling.LANCZOS)
  atlas.paste(im,(128*i+(128-im.width)//2,254-im.height))
 atlas.save(out/"pedestals.png")
pedestal_art()
def sound(folder,name,dest):
 path=out/ f"story_{dest}.pcm"
 subprocess.run(
  [
   "ffmpeg",
   "-loglevel",
   "error",
   "-y",
   "-i",
   audio/folder/(name+".ogg"),
   "-ac",
   "1",
   "-ar",
   "32000",
   "-f",
   "s16le",
   path,
  ],
  check=True,
 )
 return path.stat().st_size/64000
for i,group in enumerate(("BOTTLE","B-CHOICE","CHEERS")):
 for j in range(6 if i==1 else 5):
  sound("Voice", f"BATTLE_{group}_PHASE000_0{j}0", f"cue{i}_{j}")
for name in ("CRIME","T_PRERENDER_PUNISHMENT","KeyPuke","KeyReveal"):
 sound("SE",name,name)
sound("ME","me006","me006")
with (ROOT/"source/key_scenes.h").open("w") as header,(out/"keys.bin").open("wb") as stream:
 for name in (
  "PRERENDER_CRIME",
  "PRERENDER_PUNISHMENT",
  "PLAYER_BLOODVOMIT_A",
  "PLAYER_PRAY_SOUL_A",
 ):
  start=stream.tell()//131072
  path=ds/"source/project_from_pak/Content/Bacchus/Movie/Player"/ f"T_{name}.mp4"
  cmd=[
   "ffmpeg",
   "-v",
   "error",
   "-i",
   path,
   "-an",
   "-vf",
   "scale=512:288",
   "-pix_fmt",
   "rgb24",
   "-f",
   "rawvideo",
   "-",
  ]
  with subprocess.Popen(cmd,stdout=subprocess.PIPE) as proc:
   while raw:=proc.stdout.read(512*288*3):
    frame=remove_green(Image.frombytes("RGB",(512,288),raw))
    stream.write(tiled(frame.resize((256,256),Image.Resampling.LANCZOS)))
   if proc.wait():
    raise RuntimeError(path)
  count=stream.tell()//131072-start
  assert count>0
  print(f"static const Clip key_{name}={{{start},{count}}};",file=header)
 print(f"enum {{ KEY_ART_START={stream.tell() // 131072} }};",file=header)
 for angle in (-45,0):
  for i,name in enumerate(("Silver","Gold")):
   im=Image.open(
    ds/ f"assets/textures/Bacchus/Art/Prop/Key/T_KEY_I_0{i}_{name}Key.png"
   ).convert("RGBA")
   im=im.crop(im.getbbox()).rotate(angle,expand=True,resample=Image.Resampling.BICUBIC)
   stream.write(tiled(ImageOps.pad(im.crop(im.getbbox()),(256,256))))
 from battle_assets import english
 lines=[
  (key," ".join(text.split()))
  for key,text in english("Event").items()
  if key.startswith("EVE_050_")
 ]
 assert len(lines)==6
 print(
  "enum { GOLD_BASE=sizeof script/sizeof script[0]-1,"
  +",".join(k for k,_ in lines)
  +" };",
  file=header,
 )
 print(
  "static const struct { const char *path,*text; float duration; } gold_script[]={",
  file=header,
 )
 for key,text in lines:
  duration=0 if key.endswith(("013","015")) else sound("Voice",key,key)
  path=json.dumps(f"romfs:/story_{key}.pcm") if duration else "NULL"
  print(f"    {{{path},{json.dumps(text)},{duration:.3f}f}},",file=header)
 print("};",file=header)
