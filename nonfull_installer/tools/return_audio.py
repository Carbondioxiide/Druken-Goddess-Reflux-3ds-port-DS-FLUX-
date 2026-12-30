import csv
import json
import subprocess
import sys
from array import array
from pathlib import Path
root=Path(__file__).resolve().parents[1]
ds=Path(sys.argv[1])
with (ds/"catalog/localization/text_en.tsv").open(encoding="utf-8-sig") as f:
 strings={r[1]:r[2] for r in csv.reader(f,delimiter="\t") if len(r)>=3}
def convert(group,name):
 dest=root/"assets"/ f"story_{name}.pcm"
 source=ds/"assets/audio/Bacchus/Audio"/group/(name+".ogg")
 subprocess.run(
  [
   "ffmpeg",
   "-v",
   "error",
   "-y",
   "-i",
   source,
   "-ar",
   "32000",
   "-ac",
   "1",
   "-f",
   "s16le",
   dest,
  ],
  check=True,
 )
 return array("h",dest.read_bytes())
convert("SE","DoorIsLocked")
fill,stop,count,level,stat=[
 convert("SE",name)
 for name in ("ExpGauge_Loop","ExpGauge_Stop","LevelCountUp","LevelUp","StatUp")
]
rate=32000
length=int(0.8*rate)
gauge=(fill*(1+length//len(fill)))[:length]
for i in range(160):
 gauge[-1-i]=int(gauge[-1-i]*i/160)
for suffix,upgrade in [("Fill", False),("Level", True),("Stats", True)]:
 parts=[(0,stop,0.88)]
 if upgrade:
  parts+=[(0,count,0.55),(0,level,1.15)]
 if suffix=="Stats":
  parts.append((int(0.2*rate),stat,0.85))
 tail=[0]*max(start+len(samples) for start,samples,_ in parts)
 for start,samples,gain in parts:
  for i,sample in enumerate(samples,start):
   tail[i]+=round(sample*gain)
 end=array("h",(max(-32768,min(32767,s)) for s in tail))
 for prefix,samples in [("XP",gauge+end),("XPDone",end)]:
  (root/"assets"/ f"story_{prefix}{suffix}.pcm").write_bytes(samples.tobytes())
with (root/"source/return_audio.h").open("w") as out:
 print("static const char *const door_lines[]={",file=out)
 for key in ("SYS_BAR_DOOR","SYS_BAR_TOILET_DOOR","SYS_BAR_FAMROOM_DOOR"):
  print("    "+json.dumps(strings[key])+",",file=out)
 print("};",file=out)
