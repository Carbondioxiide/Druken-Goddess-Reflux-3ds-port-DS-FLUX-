import tempfile
from pathlib import Path
from showdown_motion import (
 ROOT,
 Image,
 frames,
 game,
 image,
 layers,
 np,
 pak,
 subprocess,
 tiled,
)
with (ROOT/"assets/level1.bin").open("wb") as out,(ROOT/"source/level1.h").open("w") as header:
 def clip(name,sequence):
  start=out.tell()//131072
  for im in sequence:
   out.write(tiled(im.convert("RGBA").resize((256,256),Image.Resampling.LANCZOS)))
  n=out.tell()//131072-start
  assert n
  print(f"static const Clip ev_{name}={{{start},{n}}};",file=header)
 for key in (
  "000_020",
  "000_040",
  "000_050",
  "000_080",
  "000_095",
  "000_100",
  "000_120",
  "020_010",
  "020_020",
  "020_025",
 ):
  clip(key,[image("T_EVENT_"+key)])
 for name in ("Wait","Yes","No"):
  clip(name,layers(next(game.rglob("T2DArray_Choise_"+name+".uexp")), False))
 for i in [2,3,4,5,6,7,8,9]:
  clip(f"face{i}",frames(next(pak.rglob(f"T_FAM_STANDBY_A_TYPEA_{i:02}.mp4"))))
 clip("strong",frames(next(pak.rglob("T_FAM_DRINK_A_TYPEA_02.mp4")), True))
 raw=subprocess.check_output(
  [
   "ffmpeg",
   "-v",
   "error",
   "-i",
   pak/"Movie/Event/T_EVENT_010_090.mp4",
   "-vf",
   "fps=12,scale=256:256",
   "-pix_fmt",
   "rgb24",
   "-f",
   "rawvideo",
   "-",
  ]
 )
 clip(
  "comic",(Image.fromarray(a) for a in np.frombuffer(raw,np.uint8).reshape(-1,256,256,3))
 )
 wave=image("T_EVENT_000_060_Wave")
 assert wave.size==(3584,2048)
 clip(
  "wave",
  (
   wave.crop((i%7*512,i//7*512,i%7*512+512,i//7*512+512))
   for i in range(28)
  ),
 )
with tempfile.TemporaryDirectory() as tmp:
 sounds=[
  "SelectGlass",
  "Drinking",
  "JustLocked",
  "CloseBarDoor",
  "ArtNext",
  "LightOn",
  "SitDown",
  "PutGlass",
 ]
 for name in sounds+[f"BATTLE_WIN_PHASE000_0{i}0" for i in range(3)]:
  src=game/"Audio"/("SE" if name in sounds else "Voice")/name
  data=src.with_suffix(".uexp").read_bytes()
  start=data.index(b"ABEU")
  sound=Path(tmp)/"effect.ueba"
  sound.write_bytes(data[start:start+28]+src.with_suffix(".ubulk").read_bytes())
  wav=sound.with_suffix(".wav")
  subprocess.run(
   ["vgmstream-cli","-i","-o",wav,sound],check=True,stdout=subprocess.DEVNULL
  )
  subprocess.run(
   [
    "ffmpeg",
    "-v",
    "error",
    "-y",
    "-i",
    wav,
    "-ac",
    "1",
    "-ar",
    "32000",
    "-f",
    "s16le",
    ROOT/ f"assets/story_{name}.pcm",
   ],
   check=True,
  )
