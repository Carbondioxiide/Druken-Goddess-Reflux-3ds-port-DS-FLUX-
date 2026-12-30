import subprocess
import numpy as np
from showdown_motion import ROOT,frames,pak,tiled
movies=pak/"Movie"
assets=ROOT/"assets"
def opening():
 cmd=[
  "ffmpeg",
  "-v",
  "error",
  "-i",
  movies/"Logo/T_PRERENDER_OP_EN.mp4",
  "-an",
  "-vf",
  "scale=256:144:flags=lanczos",
  "-pix_fmt",
  "rgb565le",
  "-f",
  "rawvideo",
  "-",
 ]
 with (
  subprocess.Popen(cmd,stdout=subprocess.PIPE) as proc,
  (assets/"opening.bin").open("wb") as out,
 ):
  while raw:=proc.stdout.read(256*144*2):
   image=np.frombuffer(raw,"<u2").reshape(18,2,2,2,32,2,2,2)
   out.write(image.transpose(0,4,1,5,2,6,3,7).tobytes())
  assert proc.wait()==0
  count=out.tell()//73728
  assert count==973
  print("opening frames",count,flush=True)
 (ROOT/"source/intro_assets.h").write_text(
  "#pragma once\n#define INTRO_FPS 24\n"
  f"#define INTRO_FRAME_COUNT {count}\n#define INTRO_DURATION_MS 40541u\n#define AUDIO_RATE 32000\n"
 )
def write_bar(stream):
 for i in range(1,16):
  start=stream.tell()//131072
  for frame in frames(next(movies.rglob(f"T_FAM_STANDBY_A_TYPEA_{i:02}.mp4"))):
   stream.write(tiled(frame))
  if stream.tell()//131072-start!=24:
   raise ValueError(f"Unexpected standby animation length: {i}")
